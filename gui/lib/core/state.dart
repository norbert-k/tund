import 'dart:convert';

enum TundStatus {
  loading('Loading', 'Looking for the TunD service.'),
  notInstalled('Not set up', 'Set up TunD once and it is always ready.'),
  off('Off', 'Turn TunD on to play with friends.'),
  waiting('Waiting for Tailscale', 'Open Tailscale and make sure it is connected.'),
  ready('Ready to play', ''),
  failed('Could not start', '');

  const TundStatus(this.label, this.description);

  final String label;
  final String description;
}

class Friend {
  const Friend({required this.name, required this.address, required this.ping});

  final String name;
  final String address;
  final int ping;
}

/// What the background service says about itself.
class TundState {
  const TundState({
    required this.status,
    this.version = '',
    this.address = '',
    this.error = '',
    this.friends = const [],
  });

  /// Throws a [FormatException] if [text] did not come from the service.
  factory TundState.parse(String text) {
    final json = jsonDecode(text);
    if (json
        case {
          'version': final String version,
          'status': final String status,
          'address': final String address,
          'error': final String error,
          'friends': final List<dynamic> friends,
        }) {
      return TundState(
        status: switch (status) {
          'off' => TundStatus.off,
          'waiting' => TundStatus.waiting,
          'ready' => TundStatus.ready,
          'failed' => TundStatus.failed,
          _ => throw FormatException('Unknown status', status),
        },
        version: version,
        address: address,
        error: error,
        friends: [for (final friend in friends) _parseFriend(friend)],
      );
    }
    throw FormatException('Not an answer from TunD', text);
  }

  final TundStatus status;
  final String version;
  final String address;
  final String error;
  final List<Friend> friends;

  bool get installed =>
      status != TundStatus.loading && status != TundStatus.notInstalled;
  bool get on => installed && status != TundStatus.off;

  String get description => switch (status) {
        TundStatus.ready => 'Your address: $address',
        TundStatus.failed => error,
        _ => status.description,
      };
}

Friend _parseFriend(Object? json) {
  if (json
      case {
        'name': final String name,
        'address': final String address,
        'ping': final int ping,
      }) {
    return Friend(name: name, address: address, ping: ping);
  }
  throw FormatException('Not a friend', '$json');
}

/// Throws a [FormatException] if [text] is not a log from the service.
List<String> parseLog(String text) {
  if (jsonDecode(text) case {'log': final List<dynamic> lines}) {
    return [for (final line in lines) '$line'];
  }
  throw FormatException('Not a log from TunD', text);
}
