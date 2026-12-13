# LogoReplacer

LogoReplacer swaps both Fortnite 14.60 logos for ZYNIX and redirects selected content requests to `http://127.0.0.1:3551`. Both images are built into the DLL.

1. Open `LogoReplacer.sln` in Visual Studio and build **Release | x64**.
2. Load `Bin\Release\LogoReplacer.dll` from your game host.
3. Call `InitializeLogoReplacer(GameImage)` on the game thread. Pass `nullptr` if the game is the main executable.
