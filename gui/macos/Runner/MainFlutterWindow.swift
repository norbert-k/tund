import Cocoa
import FlutterMacOS

class MainFlutterWindow: NSWindow {
  private(set) var hideOnClose = false

  override func awakeFromNib() {
    let flutterViewController = FlutterViewController()
    let windowFrame = self.frame
    self.contentViewController = flutterViewController
    self.setFrame(windowFrame, display: true)

    RegisterGeneratedPlugins(registry: flutterViewController)

    // Lets Dart show the window (lib/desktop/window.dart).
    let channel = FlutterMethodChannel(
      name: "tund/window", binaryMessenger: flutterViewController.engine.binaryMessenger)
    channel.setMethodCallHandler { [weak self] call, result in
      switch call.method {
      case "show":
        self?.bringToFront()
        result(nil)
      case "hideOnClose":
        self?.hideOnClose = true
        result(nil)
      default:
        result(FlutterMethodNotImplemented)
      }
    }

    super.awakeFromNib()
  }

  override func close() {
    if hideOnClose { hide() } else { super.close() }
  }

  // Without a window there is only the menu bar icon, so the Dock icon goes too.
  func hide() {
    orderOut(nil)
    NSApp.setActivationPolicy(.accessory)
  }

  func bringToFront() {
    NSApp.setActivationPolicy(.regular)
    NSApp.activate(ignoringOtherApps: true)
    makeKeyAndOrderFront(nil)
  }
}
