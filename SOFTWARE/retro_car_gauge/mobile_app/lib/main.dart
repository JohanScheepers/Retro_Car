import 'package:flutter/material.dart';
import 'package:signals_flutter/signals_flutter.dart';
import 'models/gauge_telemetry.dart';
import 'services/ble_manager.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const RetroGaugeApp());
}

class RetroGaugeApp extends StatelessWidget {
  const RetroGaugeApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'RetroGauge Companion',
      debugShowCheckedModeBanner: false,
      theme: ThemeData.dark().copyWith(
        scaffoldBackgroundColor: const Color(0xFF101211),
        colorScheme: const ColorScheme.dark(
          primary: Color(0xFFD4A359),   // Vintage Brass
          secondary: Color(0xFF2E7D32), // British Racing Green
          error: Color(0xFFD9381E),
        ),
      ),
      home: const HomeShell(),
    );
  }
}

class HomeShell extends StatefulWidget {
  const HomeShell({super.key});

  @override
  State<HomeShell> createState() => _HomeShellState();
}

class _HomeShellState extends State<HomeShell> {
  int _tabIndex = 0;
  final ble = BleManager.instance;

  @override
  void initState() {
    super.initState();
    ble.initAndConnect();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        backgroundColor: const Color(0xFF181B19),
        title: const Text('RETRO GAUGE'),
        actions: [
          Watch((context) {
            final connected = ble.isConnected.value;
            final scanning = ble.isScanning.value;
            return TextButton.icon(
              onPressed: connected ? null : ble.initAndConnect,
              icon: Icon(
                connected ? Icons.bluetooth_connected : Icons.bluetooth_searching,
                color: connected ? Colors.greenAccent : Colors.amber,
              ),
              label: Text(
                connected ? 'CONNECTED' : (scanning ? 'SCANNING...' : 'RECONNECT'),
                style: TextStyle(
                  color: connected ? Colors.greenAccent : Colors.amber,
                  fontWeight: FontWeight.bold,
                ),
              ),
            );
          }),
        ],
      ),
      body: IndexedStack(
        index: _tabIndex,
        children: const [
          LiveDashboardTab(),
          WalkAroundTestTab(),
          CalibrationSettingsTab(),
        ],
      ),
      bottomNavigationBar: NavigationBar(
        selectedIndex: _tabIndex,
        onDestinationSelected: (i) => setState(() => _tabIndex = i),
        destinations: const [
          NavigationDestination(icon: Icon(Icons.speed), label: 'Gauges'),
          NavigationDestination(icon: Icon(Icons.rv_hookup), label: 'Lamp & Trailer'),
          NavigationDestination(icon: Icon(Icons.tune), label: 'Setup'),
        ],
      ),
    );
  }
}

// ============================================================================
// TAB 1: LIVE TELEMETRY & TELLTALE DASHBOARD
// ============================================================================
class LiveDashboardTab extends StatelessWidget {
  const LiveDashboardTab({super.key});

  @override
  Widget build(BuildContext context) {
    final ble = BleManager.instance;

    return Watch((context) {
      final t = ble.telemetry.value;
      return ListView(
        padding: const EdgeInsets.all(16),
        children: [
          if (t.isCoolantLow)
            Container(
              padding: const EdgeInsets.all(14),
              margin: const EdgeInsets.only(bottom: 16),
              decoration: BoxDecoration(
                color: Colors.red.shade900,
                borderRadius: BorderRadius.circular(12),
                border: Border.all(color: Colors.redAccent, width: 2),
              ),
              child: const Row(
                children: [
                  Icon(Icons.warning_amber_rounded, color: Colors.white, size: 32),
                  SizedBox(width: 12),
                  Text('LOW RADIATOR COOLANT LEVEL!',
                      style: TextStyle(fontWeight: FontWeight.bold, fontSize: 16)),
                ],
              ),
            ),
          Row(
            children: [
              Expanded(child: _MetricCard('SPEED', t.speedKmh.toStringAsFixed(0), 'KM/H')),
              const SizedBox(width: 12),
              Expanded(child: _MetricCard('ENGINE', '${t.rpm}', 'RPM')),
            ],
          ),
          const SizedBox(height: 12),
          Row(
            children: [
              Expanded(child: _MetricCard('COOLANT', '${t.coolantTempC.toStringAsFixed(1)}°', 'CELSIUS')),
              const SizedBox(width: 12),
              Expanded(child: _MetricCard('OIL PRESS', t.oilPressureBar.toStringAsFixed(1), 'BAR')),
            ],
          ),
          const SizedBox(height: 12),
          Row(
            children: [
              Expanded(child: _MetricCard('FUEL', '${t.fuelPct}%', 'LEVEL')),
              const SizedBox(width: 12),
              Expanded(child: _MetricCard('BATTERY', '${t.batteryVolts.toStringAsFixed(1)}V', 'VOLTS')),
            ],
          ),
          const SizedBox(height: 16),
          Card(
            color: const Color(0xFF1A1E1C),
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                children: [
                  _OdoRow('Total Odometer', '${(t.totalOdoMeters / 1000).toStringAsFixed(1)} km'),
                  const Divider(),
                  _OdoRow('Trip A', '${(t.tripAMeters / 1000).toStringAsFixed(1)} km'),
                  const Divider(),
                  _OdoRow(
                    'Next Service',
                    t.serviceRemKm <= 0 ? 'SERVICE DUE NOW' : '${t.serviceRemKm} km remaining',
                    highlight: t.serviceRemKm <= 500,
                  ),
                ],
              ),
            ),
          ),
        ],
      );
    });
  }
}

// ============================================================================
// TAB 2: SOLO WALK-AROUND LAMP & TRAILER DIAGNOSTIC TESTER
// ============================================================================
class WalkAroundTestTab extends StatelessWidget {
  const WalkAroundTestTab({super.key});

  @override
  Widget build(BuildContext context) {
    final ble = BleManager.instance;

    return Watch((context) {
      final t = ble.telemetry.value;
      final latching = ble.latchModeActive.value;
      final latched = ble.latchedCircuits.value;

      final circuits = [
        ('PARK', 'Park Lights (58)', t.isParkOn),
        ('TAIL', 'Tail Lights (58L/R)', t.isTailOn),
        ('DIM', 'Dim / Low Beam (56b)', t.isDimOn),
        ('BRIGHT', 'Bright / High Beam (56a)', t.isBrightOn),
        ('LEFT', 'Left Indicator (49a-L)', t.isLeftOn),
        ('RIGHT', 'Right Indicator (49a-R)', t.isRightOn),
        ('BRAKE', 'Brake Lights (54)', t.isBrakeOn),
        ('TRAILER_C2', 'Trailer Load Detected (Relay C2)', t.isTrailerC2On),
      ];

      return ListView(
        padding: const EdgeInsets.all(16),
        children: [
          ElevatedButton.icon(
            style: ElevatedButton.styleFrom(
              backgroundColor: latching ? Colors.amber.shade800 : const Color(0xFF2E7D32),
              padding: const EdgeInsets.symmetric(vertical: 14),
            ),
            onPressed: ble.toggleWalkAroundLatch,
            icon: Icon(latching ? Icons.stop_circle : Icons.play_circle_fill),
            label: Text(
              latching
                  ? 'STOP WALK-AROUND LATCH (${latched.length}/8 VERIFIED)'
                  : 'START SOLO WALK-AROUND LATCH TEST',
              style: const TextStyle(fontWeight: FontWeight.bold),
            ),
          ),
          const SizedBox(height: 12),
          ...circuits.map((c) {
            final isVerified = latching ? latched.contains(c.$1) : c.$3;
            return Card(
              color: isVerified ? const Color(0xFF162B1E) : const Color(0xFF1A1D1B),
              child: ListTile(
                leading: Icon(
                  isVerified ? Icons.check_circle : Icons.radio_button_unchecked,
                  color: isVerified ? Colors.greenAccent : Colors.grey,
                ),
                title: Text(c.$2),
                trailing: Text(
                  isVerified ? (latching ? 'LATCHED ✓' : 'ACTIVE') : 'OFF',
                  style: TextStyle(
                    color: isVerified ? Colors.greenAccent : Colors.grey,
                    fontWeight: FontWeight.bold,
                  ),
                ),
              ),
            );
          }),
        ],
      );
    });
  }
}

// ============================================================================
// TAB 3: VEHICLE SENDER PROFILE & SERVICE INTERVAL SETUP
// ============================================================================
class CalibrationSettingsTab extends StatefulWidget {
  const CalibrationSettingsTab({super.key});

  @override
  State<CalibrationSettingsTab> createState() => _CalibrationSettingsTabState();
}

class _CalibrationSettingsTabState extends State<CalibrationSettingsTab> {
  final ble = BleManager.instance;
  final _odoController = TextEditingController();
  double _nightBrightness = 20;
  double _ppr = 2.0;

  @override
  Widget build(BuildContext context) {
    return Watch((context) {
      final activeIdx = ble.telemetry.value.activeProfileIdx;

      return ListView(
        padding: const EdgeInsets.all(16),
        children: [
          const Text('Vehicle Sender Profile', style: TextStyle(fontWeight: FontWeight.bold)),
          const SizedBox(height: 8),
          DropdownButtonFormField<int>(
            value: activeIdx < senderProfileNames.length ? activeIdx : 0,
            decoration: const InputDecoration(border: OutlineInputBorder()),
            items: List.generate(
              senderProfileNames.length,
              (i) => DropdownMenuItem(value: i, child: Text(senderProfileNames[i])),
            ),
onChanged: (idx) {
              if (idx != null) ble.sendCommand('SET_PROFILE:$idx');
            },
          ),
          const SizedBox(height: 20),
          Text(
            'RPM Pulses Per Rev: ${_ppr.toStringAsFixed(1)} (2.0 = 4-Cyl Petrol)',
          ),
          Slider(
            value: _ppr,
            min: 0.5,
            max: 6.0,
            divisions: 55,
            onChanged: (v) => setState(() => _ppr = v),
            onChangeEnd: (v) =>
                ble.sendCommand('SET_PPR:${v.toStringAsFixed(2)}'),
          ),
          const SizedBox(height: 12),
          Text('Night Mode Backlight Brightness: ${_nightBrightness.round()}%'),
          Slider(
            value: _nightBrightness,
            min: 5,
            max: 60,
            divisions: 55,
            onChanged: (v) => setState(() => _nightBrightness = v),
            onChangeEnd: (v) => ble.sendCommand('SET_NIGHT_BL:${v.round()}'),
          ),
          const SizedBox(height: 16),
          Row(
            children: [
              Expanded(
                child: TextField(
                  controller: _odoController,
                  keyboardType: TextInputType.number,
                  decoration: const InputDecoration(
                    labelText: 'Seed Initial Odometer (km)',
                    border: OutlineInputBorder(),
                  ),
                ),
              ),
              const SizedBox(width: 8),
              ElevatedButton(
                onPressed: () {
                  final km = int.tryParse(_odoController.text);
                  if (km != null) ble.sendCommand('SET_ODO_KM:$km');
                },
                child: const Text('SET'),
              ),
            ],
          ),
          const SizedBox(height: 20),
          Row(
            children: [
              Expanded(
                child: OutlinedButton(
                  onPressed: () => ble.sendCommand('RESET_TRIPA'),
                  child: const Text('RESET TRIP A'),
                ),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: ElevatedButton(
                  onPressed: () => ble.sendCommand('RESET_SERVICE'),
                  child: const Text('RESET SERVICE'),
                ),
              ),
            ],
          ),
        ],
      );
    });
  }
}

class _MetricCard extends StatelessWidget {
  final String title;
  final String value;
  final String unit;
  const _MetricCard(this.title, this.value, this.unit);
  @override
  Widget build(BuildContext context) {
    return Card(
      color: const Color(0xFF1A1E1C),
      child: Padding(
        padding: const EdgeInsets.symmetric(vertical: 18, horizontal: 12),
        child: Column(
          children: [
            Text(
              title,
              style: const TextStyle(color: Colors.grey, fontSize: 12),
            ),
            const SizedBox(height: 6),
            Text(
              value,
              style: const TextStyle(fontSize: 32, fontWeight: FontWeight.bold),
            ),
            Text(
              unit,
              style: const TextStyle(color: Color(0xFFD4A359), fontSize: 11),
            ),
          ],
        ),
      ),
    );
  }
}

class _OdoRow extends StatelessWidget {
  final String label;
  final String value;
  final bool highlight;
  const _OdoRow(this.label, this.value, {this.highlight = false});
  @override
  Widget build(BuildContext context) {
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Text(label, style: const TextStyle(color: Colors.grey)),
        Text(
          value,
          style: TextStyle(
            fontWeight: FontWeight.bold,
            color: highlight ? Colors.amber : Colors.white,
          ),
        ),
      ],
    );
  }
}
