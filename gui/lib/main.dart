import 'package:flutter/material.dart';

import 'app.dart';
import 'core/controller.dart';
import 'desktop/autostart.dart';
import 'desktop/desktop.dart';

void main(List<String> args) {
  WidgetsFlutterBinding.ensureInitialized();
  final controller = TundController();
  final navigator = GlobalKey<NavigatorState>();
  runApp(
    TundApp(
      controller: controller,
      navigatorKey: navigator,
      autostart: Autostart(),
    ),
  );
  startDesktop(controller, navigator, firstRun: args.contains('--first-run'));
}
