import 'package:flutter_test/flutter_test.dart';
import 'package:tund_gui/core/setup.dart';
import 'package:tund_gui/core/state.dart';
import 'package:tund_gui/desktop/autostart.dart';
import 'package:tund_gui/desktop/tray.dart';

void main() {
  test('reads an answer from the service', () {
    final state = TundState.parse(
      '{"version":"3.1","status":"ready","address":"10.64.1.2","error":"",'
      '"friends":[{"name":"friend-pc","address":"10.64.1.1","ping":12}]}\n',
    );

    expect(state.status, TundStatus.ready);
    expect(state.on, isTrue);
    expect(state.description, 'Your address: 10.64.1.2');
    expect(state.friends.single.name, 'friend-pc');
    expect(state.friends.single.ping, 12);
  });

  test('rejects anything else', () {
    for (final text in ['', 'HTTP/1.1 200 OK', '{}', '[]', '{"status":"x"}']) {
      expect(() => TundState.parse(text), throwsFormatException);
    }
  });

  test('describes itself in the tray', () {
    const one = TundState(
      status: TundStatus.ready,
      friends: [Friend(name: 'friend-pc', address: '10.64.1.1', ping: 12)],
    );

    expect(TrayContent.of(one).status, '1 friend online');
    expect(TrayContent.of(one).power, 'Turn off');
    expect(TrayContent.of(one), TrayContent.of(one));
    const off = TundState(status: TundStatus.off);
    expect(TrayContent.of(off).status, 'Off');
    expect(TrayContent.of(off).power, 'Turn on');
  });

  test('starts hidden at login', () {
    expect(
      menuEntry('/a b', hidden: true),
      contains('Exec="/a b/tund-gui" --hidden\n'),
    );
    expect(
      macLaunchAgent('/Apps/A&B/tund-gui'),
      contains('<string>/Apps/A&amp;B/tund-gui</string>'),
    );
  });

  test('reads a log', () {
    expect(parseLog('{"log":["a","b"]}'), ['a', 'b']);
    expect(() => parseLog('{}'), throwsFormatException);
  });

  test('writes a menu entry for Linux', () {
    final entry = menuEntry('/home/deck/.local/share/TunD');

    expect(entry, startsWith('[Desktop Entry]\n'));
    expect(entry, contains('Exec="/home/deck/.local/share/TunD/tund-gui"\n'));
  });

  test('quotes paths for the macOS prompt', () {
    final script = macSetupScript("/Apps/It's \"mine\"/tund-cli", 'install');

    expect(
      script,
      startsWith(
        r'''do shell script "'/Apps/It'\\''s \"mine\"/tund-cli' '''
        r'''install" with administrator privileges''',
      ),
    );
  });
}
