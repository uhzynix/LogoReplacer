#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Redirect
{
    inline constexpr std::wstring_view Backend = L"http://127.0.0.1:3551";

    inline std::vector<std::function<void()>> LateInitCallbacks;

    inline void RegisterLateInit(std::function<void()> Callback)
    {
        LateInitCallbacks.push_back(std::move(Callback));
    }

    inline std::wstring Resolve(std::wstring_view Url, bool& OutIsAuthRequest)
    {
        OutIsAuthRequest = false;

        if (Url.size() > 16384 || Url.find_first_of(L"\\ \t\r\n") != Url.npos || Url.find(L'\0') != Url.npos)
            return {};

        const auto Separator = Url.find(L"://");
        if (Separator != 4 && Separator != 5)
            return {};

        const auto Start = Separator + 3;
        const auto End = Url.find_first_of(L"/?#", Start);
        if (End == Url.npos || Url[End] != L'/')
            return {};

        std::wstring Origin(Url.substr(0, End));
        for (auto& Character : Origin)
            if (Character >= L'A' && Character <= L'Z')
                Character += L'a' - L'A';

        const auto Scheme = Origin.substr(0, Separator);
        if (Scheme != L"http" && Scheme != L"https")
            return {};

        auto Host = std::wstring_view(Origin).substr(Start);
        if (Host.ends_with(L":443") && Scheme == L"https")
            Host.remove_suffix(4);
        if (Host.ends_with(L":80") && Scheme == L"http")
            Host.remove_suffix(3);
        if (Host.empty() || Host.front() == L'.' || Host.find(L"..") != Host.npos ||
            Host.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789.-") != Host.npos)
            return {};

        constexpr std::wstring_view Domains[] = {
            L"ol.epicgames.com", L"ol.epicgames.net", L"on.epicgames.com", L"game-social.epicgames.com",
            L"ak.epicgames.com", L"epicgames.dev", L"superawesome.com"
        };

        const auto Suffix = Url.substr(End);
        const auto Path = Suffix.substr(0, Suffix.find_first_of(L"?#"));
        if (Path.find(L"/..") != Path.npos || Path.find(L'%') != Path.npos)
            return {};

        for (auto Domain : Domains)
        {
            if (!Host.ends_with(Domain) || (Host != Domain && Host[Host.size() - Domain.size() - 1] != L'.'))
                continue;

            if (Path.starts_with(L"/account/api/oauth/token") || Path.starts_with(L"/fortnite/api/calendar/v1/timeline"))
                OutIsAuthRequest = true;

            return std::wstring(Backend).append(Suffix);
        }
        return {};
    }

    inline std::wstring Resolve(std::wstring_view Url)
    {
        bool Ignored = false;
        return Resolve(Url, Ignored);
    }

    bool Install();
}
