import 'dart:io';

import 'package:flutter/material.dart';

import '../core/controller.dart';
import '../home/log_page.dart';
import 'autostart.dart';
import 'tray.dart';
import 'window.dart';

/// Connects the app to the desktop around it: the tray icon, the window and starting at login.
Future<void> startDesktop(
  TundController controller,
  GlobalKey<NavigatorState> navigator, {
  required bool firstRun,
}) async {
  void openLog() {
    showWindow();
    navigator.currentState
      ?..popUntil((route) => route.isFirst)
      ..push(logPageRoute(controller));
  }

  late final TundTray? tray;
  tray = TundTray.create(
    controller,
    onOpen: showWindow,
    onOpenLog: openLog,
    onQuit: () {
      tray?.dispose(); // or Windows keeps showing the icon until the mouse touches it
      exit(0);
    },
  );
  if (firstRun) await Autostart().set(true);
  if (tray == null) {
    await showWindow(); // a hidden window could not be found again
    return;
  }

  // Closing only hides the window once something really shows the icon.
  while (!await _trayIsVisible()) {
    await Future<void>.delayed(const Duration(seconds: 5));
  }
  await hideOnClose();
}

/// On Linux the panel draws the icon. It can start after this app, and GNOME has none without an
/// extension.
Future<bool> _trayIsVisible() async {
  if (!Platform.isLinux) return true;
  try {
    final result = await Process.run('gdbus', [
      'call', '--session', '--dest', 'org.freedesktop.DBus', //
      '--object-path', '/org/freedesktop/DBus',
      '--method', 'org.freedesktop.DBus.NameHasOwner',
      'org.kde.StatusNotifierWatcher',
    ]);
    return '${result.stdout}'.contains('true');
  } on ProcessException {
    return false;
  }
}
