import 'package:flutter/material.dart';

import 'core/controller.dart';
import 'home/page.dart';
import 'theme.dart';

class TundApp extends StatelessWidget {
  const TundApp({super.key, required this.controller});

  final TundController controller;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      debugShowCheckedModeBanner: false,
      title: 'TunD',
      theme: TundTheme.data,
      home: TundHomePage(controller: controller),
    );
  }
}
