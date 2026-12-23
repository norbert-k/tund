.PHONY: gui-check gui-clean mac-app

GUI_GENERATED_DIRS := \
	gui/.dart_tool \
	gui/build \
	gui/linux/flutter/ephemeral \
	gui/macos/Flutter/ephemeral \
	gui/windows/flutter/ephemeral

gui-clean:
	rm -rf $(GUI_GENERATED_DIRS)

gui-check:
	@if ! command -v flutter >/dev/null 2>&1; then \
		echo "flutter not found; install Flutter to check the GUI." >&2; \
		exit 1; \
	fi
	cd gui && flutter pub get && flutter analyze && flutter test

# The Mac app, built on a Mac: dist/TunD.app
mac-app: macos-universal
	cd gui && flutter config --enable-macos-desktop >/dev/null && flutter build macos --release
	rm -rf $(DIST)/TunD.app
	cp -R gui/build/macos/Build/Products/Release/tund-gui.app $(DIST)/TunD.app
	cp $(MACOS_UNIVERSAL_TARGET) $(DIST)/TunD.app/Contents/MacOS/tund-cli
	codesign --force --deep --sign - $(DIST)/TunD.app
	@echo "  ✓ Built $(DIST)/TunD.app"
