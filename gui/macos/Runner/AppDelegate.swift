import Cocoa
import FlutterMacOS

@main
class AppDelegate: FlutterAppDelegate {
  private var window: MainFlutterWindow? { mainFlutterWindow as? MainFlutterWindow }

  override func applicationDidFinishLaunching(_ notification: Notification) {
    super.applicationDidFinishLaunching(notification)
    if CommandLine.arguments.contains("--hidden") { window?.hide() }
  }

  override func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
    return window?.hideOnClose != true
  }

  // Opening the app again, or clicking it in the Dock, brings the window back.
  override func applicationShouldHandleReopen(
    _ sender: NSApplication, hasVisibleWindows flag: Bool
  ) -> Bool {
    window?.bringToFront()
    return false
  }

  override func applicationSupportsSecureRestorableState(_ app: NSApplication) -> Bool {
    return true
  }
}
