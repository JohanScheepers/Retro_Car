import 'dart:async';
import 'dart:convert';

import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';
import 'package:signals_flutter/signals_flutter.dart';

import '../models/gauge_telemetry.dart';

class BleManager {
  static final BleManager instance = BleManager._internal();
  BleManager._internal();

  static const String targetName = 'RetroGauge-S3';
  static final Guid serviceUuid = Guid('4fafc201-1fb5-459e-8fcc-c5c9c331914b');
  static final Guid telemetryCharUuid = Guid(
    'beb5483e-36e1-4688-b7f5-ea07361b26a8',
  );
  static final Guid configCharUuid = Guid(
    '1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e',
  );

  // Reactive Signals
  final isConnected = signal<bool>(false);
  final isScanning = signal<bool>(false);
  final telemetry = signal<GaugeTelemetry>(const GaugeTelemetry());

  // Walk-Around Latch Mode Signals
  final latchModeActive = signal<bool>(false);
  final latchedCircuits = signal<Set<String>>({});

  BluetoothDevice? _device;
  BluetoothCharacteristic? _configChar;
  StreamSubscription? _notifySub;
  StreamSubscription? _connSub;

  Future<void> initAndConnect() async {
    await [
      Permission.bluetoothScan,
      Permission.bluetoothConnect,
      Permission.locationWhenInUse,
    ].request();

    if (isScanning.value || isConnected.value) return;
    isScanning.value = true;

    await FlutterBluePlus.startScan(
      withServices: [serviceUuid],
      timeout: const Duration(seconds: 8),
    );

    FlutterBluePlus.scanResults.listen((results) async {
      for (final r in results) {
        if (r.device.platformName == targetName ||
            r.advertisementData.serviceUuids.contains(serviceUuid)) {
          await FlutterBluePlus.stopScan();
          isScanning.value = false;
          await _connectToDevice(r.device);
          break;
        }
      }
    });

    Future.delayed(const Duration(seconds: 8), () {
      if (isScanning.value) isScanning.value = false;
    });
  }

  Future<void> _connectToDevice(BluetoothDevice device) async {
    _device = device;
    await device.connect(autoConnect: false);

    _connSub?.cancel();
    _connSub = device.connectionState.listen((state) {
      isConnected.value = (state == BluetoothConnectionState.connected);
      if (!isConnected.value) {
        _notifySub?.cancel();
      }
    });

    final services = await device.discoverServices();
    for (final s in services) {
      if (s.uuid == serviceUuid) {
        for (final c in s.characteristics) {
          if (c.uuid == telemetryCharUuid) {
            await c.setNotifyValue(true);
            _notifySub?.cancel();
            _notifySub = c.onValueReceived.listen(_onTelemetryReceived);
          } else if (c.uuid == configCharUuid) {
            _configChar = c;
          }
        }
      }
    }
  }

  void _onTelemetryReceived(List<int> bytes) {
    final pkt = GaugeTelemetry.fromBytes(bytes);
    telemetry.value = pkt;

    if (latchModeActive.value) {
      final updated = Set<String>.from(latchedCircuits.value);
      if (pkt.isParkOn) updated.add('PARK');
      if (pkt.isTailOn) updated.add('TAIL');
      if (pkt.isDimOn) updated.add('DIM');
      if (pkt.isBrightOn) updated.add('BRIGHT');
      if (pkt.isLeftOn) updated.add('LEFT');
      if (pkt.isRightOn) updated.add('RIGHT');
      if (pkt.isBrakeOn) updated.add('BRAKE');
      if (pkt.isTrailerC2On) updated.add('TRAILER_C2');
      latchedCircuits.value = updated;
    }
  }

  void toggleWalkAroundLatch() {
    if (!latchModeActive.value) {
      latchedCircuits.value = {};
      latchModeActive.value = true;
    } else {
      latchModeActive.value = false;
    }
  }

  Future<void> sendCommand(String cmd) async {
    if (_configChar == null || !isConnected.value) return;
    await _configChar!.write(utf8.encode(cmd), withoutResponse: false);
  }
}
