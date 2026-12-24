import 'package:flutter/material.dart';

import 'core/controller.dart';
import 'desktop/autostart.dart';
import 'home/page.dart';
import 'theme.dart';

class TundApp extends StatelessWidget {
  const TundApp({
    super.key,
    required this.controller,
    required this.autostart,
    this.navigatorKey,
  });

  final TundController controller;
  final Autostart autostart;
  final GlobalKey<NavigatorState>? navigatorKey;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      debugShowCheckedModeBanner: false,
      title: 'TunD',
      theme: TundTheme.data,
      navigatorKey: navigatorKey,
      home: TundHomePage(controller: controller, autostart: autostart),
    );
  }
}
