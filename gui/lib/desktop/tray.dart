import 'dart:async';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:tray_manager/tray_manager.dart';

import '../core/controller.dart';
import '../core/state.dart';

/// What the tray shows. Compared before every update, so nothing flickers.
@immutable
class TrayContent {
  const TrayContent({
    required this.status,
    required this.power,
    required this.installed,
    required this.active,
  });

  factory TrayContent.of(TundState state) {
    final count = state.friends.length;
    final friends = count == 1 ? '1 friend online' : '$count friends online';
    return TrayContent(
      status: state.status == TundStatus.ready ? friends : state.status.label,
      power: state.on ? 'Turn off' : 'Turn on',
      installed: state.installed,
      active: state.status == TundStatus.ready,
    );
  }

  final String status;
  final String power;
  final bool installed;
  final bool active;

  @override
  bool operator ==(Object other) =>
      other is TrayContent &&
      other.status == status &&
      other.power == power &&
      other.installed == installed &&
      other.active == active;

  @override
  int get hashCode => Object.hash(status, power, installed, active);
}

class TundTray {
  TundTray._(
    this._controller,
    this._icon,
    this._menu,
    this._status,
    this._power,
    this._keep,
  );

  /// Returns null if this desktop has no tray, such as GNOME without its extension.
  static TundTray? create(
    TundController controller, {
    required VoidCallback onOpen,
    required VoidCallback onOpenLog,
    required VoidCallback onQuit,
  }) {
    try {
      if (!TrayManager.instance.isSupported()) return null;
      final icon = TrayIcon.createWithIdentifier('tund') ?? TrayIcon.create();
      final menu = Menu.create();
      if (icon == null || menu == null) return null;

      final status = _item('TunD', null)!..isEnabled = false;
      final power = _item('Turn off', () {
        unawaited(controller.setOn(!controller.state.on));
      })!;
      final open = _item('Open TunD', onOpen);
      final log = _item('Show log', onOpenLog);
      final quit = _item('Quit TunD app', onQuit);
      menu
        ..addItem(status)
        ..addSeparator()
        ..addItem(open)
        ..addItem(power)
        ..addItem(log)
        ..addSeparator()
        ..addItem(quit);

      icon
        ..setContextMenu(menu)
        // A click opens the menu on a Mac, and the window everywhere else.
        ..setContextMenuTrigger(
          Platform.isMacOS
              ? ContextMenuTrigger.clicked
              : ContextMenuTrigger.rightClicked,
        )
        ..addListener((event) {
          if (event is TrayIconClickedEvent && !Platform.isMacOS) onOpen();
        });
      final tray = TundTray._(controller, icon, menu, status, power, [
        open,
        log,
        quit,
      ]);
      tray._update();
      icon.setVisible(true);
      controller.addListener(tray._update);
      return tray;
    } catch (error) {
      debugPrint('No tray icon: $error');
      return null;
    }
  }

  static MenuItem? _item(String label, VoidCallback? onClick) {
    final item = MenuItem.createWithLabelAndType(label, MenuItemType.normal);
    if (onClick != null) {
      item?.addListener((event) {
        if (event is MenuItemClickedEvent) onClick();
      });
    }
    return item;
  }

  final TundController _controller;
  final TrayIcon _icon;
  final Menu _menu;
  final MenuItem _status;
  final MenuItem _power;
  final List<MenuItem?> _keep; // the menu does not hold on to its items
  Image? _image;
  TrayContent? _shown;

  void _update() {
    final next = TrayContent.of(_controller.state);
    if (next == _shown) return;
    if (next.active != _shown?.active) _setImage(active: next.active);
    _status.label = next.status;
    _power
      ..label = next.power
      ..isEnabled = next.installed;
    _icon.setTooltip('TunD: ${next.status}');
    _shown = next;
  }

  void _setImage({required bool active}) {
    final name = Platform.isMacOS
        ? 'assets/tray_mac.png'
        : (active ? 'assets/tray.png' : 'assets/tray_off.png');
    final image = ImageAsset.fromAsset(name);
    if (image == null) return;
    _icon
      ..isIconTemplate = Platform
          .isMacOS // follows the menu bar color
      ..icon = image;
    _image?.dispose();
    _image = image;
  }

  void dispose() {
    _controller.removeListener(_update);
    _icon.setVisible(false);
    _icon.dispose();
    _menu.dispose();
    for (final item in [_status, _power, ..._keep]) {
      item?.dispose();
    }
    _image?.dispose();
  }
}
