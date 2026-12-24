import 'package:flutter/services.dart';

const _channel = MethodChannel('tund/window');

/// Brings the window to the front. Implemented in the runner of each platform.
Future<void> showWindow() => _channel.invokeMethod('show');

/// Makes the close button hide the window instead of ending the app.
Future<void> hideOnClose() => _channel.invokeMethod('hideOnClose');
