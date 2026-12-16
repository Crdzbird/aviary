import 'package:aviary_lite/aviary_lite.dart';
import 'package:aviary_lite_example/main.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';

Future<void> _tap(WidgetTester tester, String label) async {
  await tester.tap(find.text(label));
  await tester.pumpAndSettle();
}

/// The example app as built for a device, with the engine its build put
/// in the bundle: a proof, a finalized block, a record and a consensus round.
void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('the built app drives the bundled engine', (tester) async {
    await Aviary.ensureInitialized();
    expect(Aviary.loadedFrom, isNotNull);
    await tester.pumpWidget(const ExampleApp());
    await _tap(tester, 'Run');
    expect(find.textContaining('balance proof verifies: true'), findsOneWidget);

    await _tap(tester, 'Events');
    await _tap(tester, 'Send 10');
    await _tap(tester, 'Commit block');
    expect(find.textContaining('block 1 finalized'), findsOneWidget);

    await _tap(tester, 'Records');
    await _tap(tester, 'Register');
    await _tap(tester, 'Service');
    await _tap(tester, 'Hand to lab');
    await _tap(tester, 'Verify');
    expect(find.textContaining('state root: true'), findsOneWidget);

    await _tap(tester, 'Network');
    await _tap(tester, 'Start consensus');
    expect(find.text('Validator 3 at height 1'), findsOneWidget);
  });
}
