#include "../Source/Redirect.h"
#include "../Source/GameWordmarkImages.h"

#include <Windows.h>
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>

int main()
{
    using Redirect::Resolve;
    assert(Resolve(L"https://Fortnite-Public.ol.epicgames.com/content/api/pages/fortnite-game?q=1") ==
        L"http://127.0.0.1:3551/content/api/pages/fortnite-game?q=1");
    assert(Resolve(L"https://ol.epicgames.net:443/fortnite/api/v2/versioncheck/Windows") ==
        L"http://127.0.0.1:3551/fortnite/api/v2/versioncheck/Windows");
    assert(Resolve(L"https://ol.epicgames.com/account/api/oauth/token") ==
        L"http://127.0.0.1:3551/account/api/oauth/token");
    assert(Resolve(L"https://fakeol.epicgames.com/content/api/pages").empty());
    assert(Resolve(L"https://ol.epicgames.com/content/api/pages2") ==
        L"http://127.0.0.1:3551/content/api/pages2");
    assert(Resolve(L"https://ol.epicgames.com/content/api/pages/../account").empty());
    assert(Resolve(L"https://user@ol.epicgames.com/content/api/pages").empty());
    assert(Resolve(L"http://127.0.0.1:3551/content/api/pages").empty());

    constexpr auto Path = L"Bin\\Release\\LogoReplacer.dll";
    std::ifstream File(Path, std::ios::binary);
    std::vector<unsigned char> Bytes(std::istreambuf_iterator<char>{File}, {});
    const auto Embedded = [&](const auto& Image)
    {
        return std::search(Bytes.begin(), Bytes.end(), std::begin(Image), std::end(Image)) != Bytes.end();
    };
    assert(Embedded(GameWordmarkImages::Wordmark256));
    assert(Embedded(GameWordmarkImages::Wordmark512));

    auto Module = LoadLibraryW(Path);
    assert(Module);
    using Initialize = BOOL(WINAPI*)(HMODULE);
    auto Start = reinterpret_cast<Initialize>(GetProcAddress(Module, "InitializeLogoReplacer"));
    assert(Start && !Start(nullptr));
    FreeLibrary(Module);
}
