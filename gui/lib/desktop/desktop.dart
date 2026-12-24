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
  if (tray != null) {
    await hideOnClose();
  } else {
    // Without a tray icon a hidden window could not be found again.
    await showWindow();
  }
  if (firstRun) await Autostart().set(true);
}
