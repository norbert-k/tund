# TunD app

The window for the TunD background service, built with Flutter for Windows, Linux and macOS.

It does not contain any networking. It talks to the service on `127.0.0.1:9910` (`src/service/service.c`) and runs `tund-cli install` or `tund-cli uninstall`, for which the system asks for permission. The app itself never needs administrator rights.

`tund-cli` must be in the same folder as the app. On macOS that is `TunD.app/Contents/MacOS`. On Windows `wintun.dll` must be there too.

- `lib/core/service.dart`: asks the service for its state
- `lib/core/setup.dart`: the permission prompt of each system
- `lib/core/controller.dart`: what the window shows
- `lib/home/`: the window and the log page
- `lib/desktop/`: tray icon, hiding the window, opening at login

`bundledVersion` in `controller.dart` must match `src/app/version.h`, because the app offers an update when the installed service differs.

```bash
make gui-check   # analyze and test
make mac-app     # on a Mac: dist/TunD.app
```

The app bundles Space Grotesk under the SIL Open Font License 1.1, see `assets/fonts/OFL-SpaceGrotesk.txt`.
