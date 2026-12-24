import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'state.dart';

/// Talks to the TunD background service on this computer (src/service/service.c).
class TundService {
  static const _port = 9910;
  static const _timeout = Duration(seconds: 2);

  Future<TundState?> status() => _request('status', TundState.parse);
  Future<TundState?> setOn(bool on) =>
      _request(on ? 'on' : 'off', TundState.parse);

  /// Null if the service is not running or too old to have a log.
  Future<List<String>?> log() => _request('log', parseLog);

  /// Returns null if the service is not running.
  Future<T?> _request<T>(String command, T Function(String) parse) async {
    Socket? socket;
    try {
      socket = await Socket.connect(
        InternetAddress.loopbackIPv4,
        _port,
        timeout: _timeout,
      );
      socket.write('tund 1 $command\n');
      final text = await const Utf8Decoder(allowMalformed: true)
          .bind(socket)
          .join()
          .timeout(_timeout);
      return parse(text);
    } on IOException {
      return null;
    } on TimeoutException {
      return null;
    } on FormatException {
      return null;
    } finally {
      socket?.destroy();
    }
  }
}
