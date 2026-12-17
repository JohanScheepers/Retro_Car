import 'dart:typed_data';

class GaugeTelemetry {
  final int rpm;
  final double speedKmh;
  final double coolantTempC;
  final double oilPressureBar;
  final int fuelPct;
  final double batteryVolts;
  final int totalOdoMeters;
  final int tripAMeters;
  final int serviceRemKm;
  final int statusFlags;
  final int activeProfileIdx;

  const GaugeTelemetry({
    this.rpm = 0,
    this.speedKmh = 0.0,
    this.coolantTempC = 0.0,
    this.oilPressureBar = 0.0,
    this.fuelPct = 0,
    this.batteryVolts = 0.0,
    this.totalOdoMeters = 0,
    this.tripAMeters = 0,
    this.serviceRemKm = 10000,
    this.statusFlags = 0,
    this.activeProfileIdx = 0,
  });

  factory GaugeTelemetry.fromBytes(List<int> bytes) {
    if (bytes.length < 24) return const GaugeTelemetry();
    final data = ByteData.sublistView(Uint8List.fromList(bytes));

    return GaugeTelemetry(
      rpm: data.getUint16(0, Endian.little),
      speedKmh: data.getUint16(2, Endian.little) / 10.0,
      coolantTempC: data.getInt16(4, Endian.little) / 10.0,
      oilPressureBar: data.getUint16(6, Endian.little) / 10.0,
      fuelPct: data.getUint8(8),
      batteryVolts: data.getUint16(9, Endian.little) / 1000.0,
      totalOdoMeters: data.getUint32(11, Endian.little),
      tripAMeters: data.getUint32(15, Endian.little),
      serviceRemKm: data.getInt32(19, Endian.little),
      statusFlags: data.getUint16(23, Endian.little),
      activeProfileIdx: bytes.length >= 26 ? data.getUint8(25) : 0,
    );
  }

  // Status Bitmask Helpers (Matches config.h StatusBits enum)
  bool get isNightMode => (statusFlags & (1 << 0)) != 0;
  bool get isCoolantLow => (statusFlags & (1 << 1)) != 0;
  bool get isOilSwLow => (statusFlags & (1 << 2)) != 0;
  bool get isHandbrake => (statusFlags & (1 << 3)) != 0;
  bool get isParkOn => (statusFlags & (1 << 4)) != 0;
  bool get isTailOn => (statusFlags & (1 << 5)) != 0;
  bool get isDimOn => (statusFlags & (1 << 6)) != 0;
  bool get isBrightOn => (statusFlags & (1 << 7)) != 0;
  bool get isLeftOn => (statusFlags & (1 << 8)) != 0;
  bool get isRightOn => (statusFlags & (1 << 9)) != 0;
  bool get isBrakeOn => (statusFlags & (1 << 10)) != 0;
  bool get isTrailerC2On => (statusFlags & (1 << 11)) != 0;
  bool get hasGpsFix => (statusFlags & (1 << 12)) != 0;
  bool get isServiceDue => (statusFlags & (1 << 13)) != 0;
}

const List<String> senderProfileNames = [
  'Land Rover (Smiths)',
  'Chev / GM (65–97)',
  'Ford / Jeep (Classic)',
  'VDO (10–180 Ω)',
  'Toyota / Nissan',
  'AutoMeter / SW (240–33 Ω)',
  'Custom (3-Point Curve)',
];
