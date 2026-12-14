#pragma once

#include <string>
#include <string_view>

namespace Redirect
{
    inline constexpr std::wstring_view Backend = L"http://127.0.0.1:3551";

    inline bool IsEpicHost(std::wstring_view Host)
    {
        constexpr std::wstring_view Domains[] = {
            L"ol.epicgames.com",
            L"ol.epicgames.net",
            L"on.epicgames.com",
            L"game-social.epicgames.com",
            L"ak.epicgames.com",
            L"epicgames.dev",
            L"superawesome.com"
        };

        if (Host.empty() || Host.front() == L'.' || Host.find(L"..") != Host.npos ||
            Host.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789.-") != Host.npos)
            return false;

        for (auto Domain : Domains)
        {
            if (Host == Domain)
                return true;

            if (Host.size() > Domain.size() && Host.ends_with(Domain) && Host[Host.size() - Domain.size() - 1] == L'.')
                return true;
        }

        return false;
    }

    inline std::wstring Resolve(std::wstring_view Url)
    {
        if (Url.size() > 16384 || Url.find_first_of(L"\\ \t\r\n") != Url.npos || Url.find(L'\0') != Url.npos)
            return {};

        const auto SchemeEnd = Url.find(L"://");
        if (SchemeEnd != 4 && SchemeEnd != 5)
            return {};

        const auto HostStart = SchemeEnd + 3;
        const auto PathStart = Url.find_first_of(L"/?#", HostStart);
        if (PathStart == Url.npos || Url[PathStart] != L'/')
            return {};

        std::wstring Origin(Url.substr(0, PathStart));
        for (auto& Character : Origin)
        {
            if (Character >= L'A' && Character <= L'Z')
                Character += L'a' - L'A';
        }

        const auto Scheme = Origin.substr(0, SchemeEnd);
        if (Scheme != L"http" && Scheme != L"https")
            return {};

        auto Host = std::wstring_view(Origin).substr(HostStart);
        if (Scheme == L"https" && Host.ends_with(L":443"))
            Host.remove_suffix(4);
        else if (Scheme == L"http" && Host.ends_with(L":80"))
            Host.remove_suffix(3);

        if (!IsEpicHost(Host))
            return {};

        const auto PathAndQuery = Url.substr(PathStart);
        const auto Path = PathAndQuery.substr(0, PathAndQuery.find_first_of(L"?#"));
        if (Path.find(L"/..") != Path.npos || Path.find(L'%') != Path.npos)
            return {};

        return std::wstring(Backend).append(PathAndQuery);
    }

    bool Install();
}
