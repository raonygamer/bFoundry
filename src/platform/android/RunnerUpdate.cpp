#include <foundry/platform/RunnerDigest.hpp>
#include <foundry/updates/Installation.hpp>
#include <foundry/updates/Workspace.hpp>

#include <foundry/host/platform/android/Environment.hpp>

#include <SDL3/SDL_system.h>
#include <jni.h>

#include <cstdlib>

namespace foundry::platform
{
    namespace
    {
        /// Owns a bounded local frame for a call on the native update thread.
        class JavaFrame
        {
        public:
            /// Attaches the calling worker and reserves local references.
            JavaFrame() :
                VM(static_cast<JNIEnv*>(host::platform::android::GetJNIEnvironment()))
            {
                if (!VM || VM->PushLocalFrame(12) < 0)
                {
                    if (VM)
                        VM->ExceptionClear();
                    throw std::runtime_error("Android update service unavailable");
                }
            }

            /// Releases all JNI references and clears pending exceptions before returning to C++.
            ~JavaFrame()
            {
                if (VM->ExceptionCheck())
                    VM->ExceptionClear();
                VM->PopLocalFrame(nullptr);
            }

            /// A local frame has exactly one owner on its originating thread.
            JavaFrame(const JavaFrame&) = delete;
            /// Frames cannot be reassigned.
            JavaFrame& operator=(const JavaFrame&) = delete;

            /// @param value JNI result, with null signalling failure.
            /// @tparam T JNI object or method identifier.
            /// @return Checked result or a native exception.
            template <class T>
            T Require(T value) const
            {
                if (VM->ExceptionCheck() || !value)
                    throw std::runtime_error("Android update operation failed");
                return value;
            }

            JNIEnv* VM; ///< Valid only for the update worker.
        };
    }

    std::string RunnerDigest(const std::filesystem::path& file, const runner::package::Path&, std::stop_token stop)
    {
        const JavaFrame java;
        auto* vm = java.VM;
        const auto type = java.Require(vm->FindClass("java/security/MessageDigest"));
        const auto create = java.Require(vm->GetStaticMethodID(type, "getInstance", "(Ljava/lang/String;)Ljava/security/MessageDigest;"));
        const auto update = java.Require(vm->GetMethodID(type, "update", "([BII)V"));
        const auto finish = java.Require(vm->GetMethodID(type, "digest", "()[B"));
        const auto algorithm = java.Require(vm->NewStringUTF("SHA-256"));
        const auto hash = java.Require(vm->CallStaticObjectMethod(type, create, algorithm));
        const auto buffer = java.Require(vm->NewByteArray(DigestBlockSize));
        ReadForDigest(file, stop, [&](unsigned char* data, unsigned int count)
        {
            const auto length = static_cast<jsize>(count);
            vm->SetByteArrayRegion(buffer, 0, length, reinterpret_cast<const jbyte*>(data));
            java.Require(true);
            vm->CallVoidMethod(hash, update, buffer, 0, length);
            java.Require(true);
        });
        Digest result;
        const auto digest = java.Require(static_cast<jbyteArray>(vm->CallObjectMethod(hash, finish)));
        java.Require(vm->GetArrayLength(digest) == static_cast<jsize>(result.size()));
        vm->GetByteArrayRegion(digest, 0, static_cast<jsize>(result.size()), reinterpret_cast<jbyte*>(result.data()));
        java.Require(true);
        return Hex(result);
    }
}

namespace foundry::updates
{
    /// @return True for authorized installs, or false when the player must allow this app in Android settings.
    bool PrepareAndroidInstallation()
    {
        const platform::JavaFrame java;
        const auto activity = java.Require(static_cast<jobject>(SDL_GetAndroidActivity()));
        const auto type = java.Require(java.VM->GetObjectClass(activity));
        const auto prepare = java.Require(java.VM->GetMethodID(type, "prepareRunnerUpdate", "()Z"));
        const auto allowed = java.VM->CallBooleanMethod(activity, prepare);
        java.Require(true);
        return allowed == JNI_TRUE;
    }

    std::filesystem::path GetUpdateDirectory(const Installation&)
    {
        const char* cache = std::getenv("BRUNNER_CACHE_DIR");
        if (!cache || cache[0] != '/')
            throw std::runtime_error("No private Android cache");
        return cache;
    }

    Phase Apply(Workspace& area, const Release& release, std::stop_token, const std::function<void()>& commit)
    {
        const platform::JavaFrame java;
        const auto activity = java.Require(static_cast<jobject>(SDL_GetAndroidActivity()));
        const auto type = java.Require(java.VM->GetObjectClass(activity));
        const auto install = java.Require(java.VM->GetMethodID(type, "installRunnerUpdate", "(Ljava/lang/String;)V"));
        const auto path = java.Require(java.VM->NewStringUTF((area.GetDirectory() / release.File).c_str()));
        commit();
        java.VM->CallVoidMethod(activity, install, path);
        java.Require(true);
        return Phase::Confirmation;
    }
}
