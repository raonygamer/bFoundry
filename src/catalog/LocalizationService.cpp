#include "LocalizationService.hpp"
#include "../settings/Selection.hpp"
#include "Catalog.hpp"
#include <memory>

namespace localization
{
    blackout::LocalizationOwner LocalizationService::connect(const blackout::ModAPI* api)
    {
        if (!api || api->Size < sizeof(*api) || !api->ID || !api->Directory)
            return 0;
        auto owner = std::make_unique<blackout::LocalizationOwner>();
        *owner = Catalog::instance().attach(api->ID, std::filesystem::u8path(api->Directory));
        if (!*owner)
            return 0;
        auto release = [](void* registration)
        {
            std::unique_ptr<blackout::LocalizationOwner> ticket(static_cast<blackout::LocalizationOwner*>(registration));
            Catalog::instance().detach(*ticket);
        };
        if (!api->trackRegistration(blackout::I18NService, owner.get(), release))
        {
            Catalog::instance().detach(*owner);
            return 0;
        }
        auto id = *owner;
        owner.release();
        return id;
    }

    bool LocalizationService::publish(const blackout::ModAPI& api)
    {
        using namespace blackout;
        static const I18N s_Service{
            connect,
            [](LocalizationOwner o, const Language& l)
        {
            return Catalog::instance().language(o, l);
        },
            [](LocalizationOwner o, const TextKey* v, std::size_t n)
        {
            return (!n || v) && Catalog::instance().keys(o, { v, n });
        },
            [](LocalizationOwner o, const char* tag, const Translation* v, std::size_t n, int p)
        {
            return (!n || v) && Catalog::instance().translations(o, tag, { v, n }, p);
        },
            [](LocalizationOwner o, const char* tag, const LanguageResource* v, std::size_t n, int p)
        {
            return (!n || v) && Catalog::instance().resources(o, tag, { v, n }, p);
        },
            [](LocalizationOwner o, const char* path)
        {
            return Catalog::instance().asset(o, path);
        },
            [](LocalizationOwner o)
        {
            Catalog::instance().clear(o);
        },
            [](void* context, I18N::VisitLanguage visit)
        {
            if (visit)
                for (const auto& l : Catalog::instance().languages()) visit(context, { l.ID.c_str(), l.Name.c_str(), l.Fallback.c_str(), l.Domains });
        },
            Selection::select,
            [](void* context, I18N::WriteText write)
        {
            auto text = Catalog::instance().active();
            if (write)
                write(context, text.data(), text.size());
        },
            [](const char* key)
        {
            return Catalog::instance().hasKey(key);
        },
            [](const char* tag, const char* key)
        {
            return Catalog::instance().hasTranslation(tag, key);
        },
            [](const char* tag, const char* key, const FormatArgument* args, std::size_t n, void* context, I18N::WriteText write)
        {
            if (!write || (n && !args))
                return false;
            bool found{};
            auto value = Catalog::instance().text(tag, key, { args, n }, found);
            write(context, value.data(), value.size());
            return found;
        },
            [](const char* tag, const char* key, LocalizationDomain domain, void* context, I18N::WriteText write)
        {
            if (!write)
                return false;
            auto value = Catalog::instance().resource(tag, key, domain);
            write(context, value.data(), value.size());
            return !value.empty();
        }
        };
        return api.publishService(I18NService, &s_Service);
    }
}
