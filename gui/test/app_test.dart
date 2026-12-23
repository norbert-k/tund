import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:tund_gui/app.dart';
import 'package:tund_gui/core/controller.dart';
import 'package:tund_gui/core/service.dart';
import 'package:tund_gui/core/setup.dart';
import 'package:tund_gui/core/state.dart';

class FakeService extends TundService {
  TundState? state;

  @override
  Future<TundState?> status() async => state;

  @override
  Future<TundState?> setOn(bool on) async => state =
      on ? ready : const TundState(status: TundStatus.off, version: bundledVersion);
}

class FakeSetup extends TundSetup {
  FakeSetup(this.service);

  final FakeService service;
  bool fail = false;

  @override
  Future<void> install() async {
    if (fail) throw const SetupException('Setup was cancelled.');
    service.state = ready;
  }

  @override
  Future<void> uninstall() async => service.state = null;
}

const ready = TundState(
  status: TundStatus.ready,
  version: bundledVersion,
  address: '10.64.1.2',
  friends: [Friend(name: 'friend-pc', address: '10.64.1.1', ping: 12)],
);

void main() {
  late FakeService service;
  late FakeSetup setup;

  setUp(() {
    service = FakeService();
    setup = FakeSetup(service);
  });

  Future<void> open(WidgetTester tester) async {
    await tester.pumpWidget(TundApp(
        controller: TundController(service: service, setup: setup)));
    await tester.pumpAndSettle();
  }

  testWidgets('sets up the service', (tester) async {
    await open(tester);
    expect(find.text('Not set up'), findsOneWidget);
    expect(find.byType(Switch), findsNothing);

    await tester.tap(find.text('Set up TunD'));
    await tester.pumpAndSettle();
    expect(find.text('Ready to play'), findsOneWidget);
    expect(find.text('friend-pc'), findsOneWidget);
    await tester.pumpWidget(const SizedBox());
  });

  testWidgets('says why setup failed', (tester) async {
    setup.fail = true;
    await open(tester);
    await tester.tap(find.text('Set up TunD'));
    await tester.pumpAndSettle();
    expect(find.text('Setup was cancelled.'), findsOneWidget);
    expect(find.text('Set up TunD'), findsOneWidget);
    await tester.pumpWidget(const SizedBox());
  });

  testWidgets('turns off and on', (tester) async {
    service.state = ready;
    await open(tester);
    await tester.tap(find.byType(Switch));
    await tester.pumpAndSettle();
    expect(find.text('Off'), findsOneWidget);
    expect(find.text('friend-pc'), findsNothing);

    await tester.tap(find.byType(Switch));
    await tester.pumpAndSettle();
    expect(find.text('Ready to play'), findsOneWidget);
    await tester.pumpWidget(const SizedBox());
  });

  testWidgets('offers an update for an older service', (tester) async {
    service.state = const TundState(status: TundStatus.off, version: '3.0');
    await open(tester);
    expect(find.text('Update TunD'), findsOneWidget);
    await tester.tap(find.text('Update TunD'));
    await tester.pumpAndSettle();
    expect(find.text('Update TunD'), findsNothing);
    await tester.pumpWidget(const SizedBox());
  });

  testWidgets('removes the service after a question', (tester) async {
    service.state = ready;
    await open(tester);
    await tester.tap(find.byTooltip('More'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Remove TunD from this computer'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Remove'));
    await tester.pumpAndSettle();
    await tester.pump(const Duration(seconds: 1));
    await tester.pumpAndSettle();
    expect(find.text('Not set up'), findsOneWidget);
    await tester.pumpWidget(const SizedBox());
  });
}
