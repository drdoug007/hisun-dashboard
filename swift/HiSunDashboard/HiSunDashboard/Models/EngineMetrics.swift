import Foundation

struct EngineMetrics: Equatable {
    let rpm: Int
    let coolantC: Int
    let voltage: Double
    let tps: Int
    let timestamp: Date

    init(rpm: Int, coolantC: Int, voltage: Double, tps: Int, timestamp: Date = Date()) {
        self.rpm = rpm
        self.coolantC = coolantC
        self.voltage = voltage
        self.tps = tps
        self.timestamp = timestamp
    }

    /// Parses the 6-byte packed little-endian `engine_metrics_t` struct:
    /// Offset 0: uint16 rpm
    /// Offset 2: int16  coolant_c
    /// Offset 4: uint8  volt_x10
    /// Offset 5: uint8  tps
    init?(data: Data) {
        guard data.count == 6 else { return nil }
        let bytes = [UInt8](data)

        let rawRpm = UInt16(bytes[0]) | (UInt16(bytes[1]) << 8)
        let rawCoolant = Int16(bitPattern: UInt16(bytes[2]) | (UInt16(bytes[3]) << 8))

        self.rpm = Int(rawRpm)
        self.coolantC = Int(rawCoolant)
        self.voltage = Double(bytes[4]) / 10.0
        self.tps = Int(bytes[5])
        self.timestamp = Date()
    }

    static let zero = EngineMetrics(rpm: 0, coolantC: 0, voltage: 0.0, tps: 0)
}
