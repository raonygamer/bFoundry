#include <foundry/platform/HTTPS.hpp>

#include <foundry/host/platform/android/Environment.hpp>

#include <jni.h>

#include <array>
#include <format>
#include <stdexcept>

namespace foundry::host::platform::android
{
    /// Optional on bRunner builds predating the online browser.
    void* GetJNIEnvironment() noexcept __attribute__((weak));
}

namespace foundry::platform
{
    namespace
    {
        /// Holds one HTTPS connection and its JNI references for a worker request.
        struct Connection
        {
            JNIEnv* VM;                     ///< Current worker environment.
            jobject Handle = nullptr;       ///< Open URL connection.
            jmethodID Disconnect = nullptr; ///< Releases the socket on every exit path.

            /// Frees pending references even after an I/O failure.
            ~Connection()
            {
                VM->ExceptionClear();
                if (Handle && Disconnect)
                    VM->CallVoidMethod(Handle, Disconnect);
                VM->ExceptionClear();
                VM->PopLocalFrame(nullptr);
            }

            /// Turns Java failures into a neutral error without exposing the request URL.
            void Check() const
            {
                if (VM->ExceptionCheck())
                    throw std::runtime_error("HTTPS transfer failed");
            }

            /// Resolves a platform method before calling it.
            ///
            /// @param type Declaring class.
            /// @param name Java name.
            /// @param signature JNI method descriptor.
            /// @return Non-null method or an exception.
            jmethodID Method(jclass type, const char* name, const char* signature) const
            {
                auto method = VM->GetMethodID(type, name, signature);
                Check();
                return method;
            }
        };
    }

    std::string HTTPSRequest::Get()
    {
        using foundry::host::platform::android::GetJNIEnvironment;
        auto* vm = GetJNIEnvironment ? static_cast<JNIEnv*>(GetJNIEnvironment()) : nullptr;
        if (!vm)
            throw std::runtime_error("Update bRunner for network access");
        if (vm->PushLocalFrame(24) < 0)
        {
            vm->ExceptionClear();
            throw std::runtime_error("HTTPS unavailable");
        }
        Connection connection = { vm };
        auto urlClass = vm->FindClass("java/net/URL");
        connection.Check();
        auto type = vm->FindClass("javax/net/ssl/HttpsURLConnection");
        connection.Check();
        auto address = vm->NewStringUTF(("https://" + Host + Path).c_str());
        connection.Check();
        auto url = vm->NewObject(urlClass, connection.Method(urlClass, "<init>", "(Ljava/lang/String;)V"), address);
        connection.Check();
        auto handle = vm->CallObjectMethod(url, connection.Method(urlClass, "openConnection", "()Ljava/net/URLConnection;"));
        connection.Check();
        if (!handle || !vm->IsInstanceOf(handle, type))
            throw std::runtime_error("HTTPS unavailable");
        connection.Handle = handle;
        connection.Disconnect = connection.Method(type, "disconnect", "()V");
        vm->CallVoidMethod(handle, connection.Method(type, "setInstanceFollowRedirects", "(Z)V"), JNI_FALSE);
        connection.Check();
        vm->CallVoidMethod(handle, connection.Method(type, "setConnectTimeout", "(I)V"), 8000);
        connection.Check();
        vm->CallVoidMethod(handle, connection.Method(type, "setReadTimeout", "(I)V"), 12000);
        connection.Check();
        vm->CallVoidMethod(handle, connection.Method(type, "setUseCaches", "(Z)V"), JNI_FALSE);
        connection.Check();
        const auto property = connection.Method(type, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
        const auto setHeader = [&](const char* field, const char* contents)
        {
            const auto name = vm->NewStringUTF(field);
            connection.Check();
            const auto value = vm->NewStringUTF(contents);
            connection.Check();
            vm->CallVoidMethod(handle, property, name, value);
            connection.Check();
        };
        setHeader("User-Agent", "bFoundry/1");
        if (!Header.first.empty())
            setHeader(Header.first.c_str(), Header.second.c_str());
        const jint status = vm->CallIntMethod(handle, connection.Method(type, "getResponseCode", "()I"));
        connection.Check();
        if (status >= 300 && status < 400)
        {
            auto name = vm->NewStringUTF("Location");
            connection.Check();
            auto target = static_cast<jstring>(vm->CallObjectMethod(handle, connection.Method(type, "getHeaderField", "(Ljava/lang/String;)Ljava/lang/String;"), name));
            connection.Check();
            if (!target || !vm->GetStringLength(target) || vm->GetStringLength(target) > 8192)
                throw std::runtime_error("Invalid redirect");
            std::string next(static_cast<std::size_t>(vm->GetStringUTFLength(target)), '\0');
            vm->GetStringUTFRegion(target, 0, vm->GetStringLength(target), next.data());
            connection.Check();
            return next;
        }
        if (status != 200)
            throw std::runtime_error(std::format("HTTP {}", status));
        auto stream = vm->CallObjectMethod(handle, connection.Method(type, "getInputStream", "()Ljava/io/InputStream;"));
        connection.Check();
        auto input = vm->FindClass("java/io/InputStream");
        connection.Check();
        auto read = connection.Method(input, "read", "([B)I");
        std::array<char, 65536> buffer;
        auto bytes = vm->NewByteArray(static_cast<jsize>(buffer.size()));
        connection.Check();
        while (!Stop.stop_requested())
        {
            const jint count = vm->CallIntMethod(stream, read, bytes);
            connection.Check();
            if (count < 0)
            {
                vm->CallVoidMethod(stream, connection.Method(input, "close", "()V"));
                connection.Check();
                return {};
            }
            vm->GetByteArrayRegion(bytes, 0, count, reinterpret_cast<jbyte*>(buffer.data()));
            connection.Check();
            if (!count || !Write(buffer.data(), static_cast<std::size_t>(count)))
                break;
        }
        throw std::runtime_error("HTTPS transfer interrupted");
    }
}
