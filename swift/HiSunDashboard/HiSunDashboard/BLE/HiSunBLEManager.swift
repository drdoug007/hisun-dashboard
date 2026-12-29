import Foundation
import CoreBluetooth
import Observation

enum ConnectionState: String {
    case poweredOff = "Bluetooth Off"
    case unauthorized = "Unauthorized"
    case scanning = "Scanning..."
    case connecting = "Connecting..."
    case connected = "Connected"
    case mock = "Mock Mode"
}

@Observable
final class HiSunBLEManager: NSObject {
    static let serviceUUID = CBUUID(string: "4FAFC201-1FB5-459E-8FCC-C5C9C331914B")
    static let metricsUUID = CBUUID(string: "4FAFC202-1FB5-459E-8FCC-C5C9C331914B")

    var connectionState: ConnectionState = .scanning
    var metrics: EngineMetrics = .zero
    var isStale: Bool = true
    var isMockMode: Bool = false {
        didSet {
            if isMockMode {
                stopBLE()
                startMock()
            } else {
                stopMock()
                startScanningIfReady()
            }
        }
    }

    private var centralManager: CBCentralManager?
    private var peripheral: CBPeripheral?
    private var watchdogTimer: Timer?
    private var mockTimer: Timer?
    
    private let logger = TelemetryLogger()
    var isRecording = false
    var lastLogPath: String?
    var loggedRows = 0


    override init() {
        super.init()
        centralManager = CBCentralManager(delegate: self, queue: .main)
        startWatchdog()
    }

    func reconnect() {
        guard !isMockMode else { return }
        if let peripheral {
            centralManager?.cancelPeripheralConnection(peripheral)
            self.peripheral = nil
        }
        startScanningIfReady()
    }

    private func startScanningIfReady() {
        guard let central = centralManager, central.state == .poweredOn else { return }
        connectionState = .scanning
        central.scanForPeripherals(
            withServices: [Self.serviceUUID],
            options: [CBCentralManagerScanOptionAllowDuplicatesKey: false]
        )
    }

    private func stopBLE() {
        centralManager?.stopScan()
        if let peripheral {
            centralManager?.cancelPeripheralConnection(peripheral)
            self.peripheral = nil
        }
    }

    private func startWatchdog() {
        watchdogTimer?.invalidate()
        watchdogTimer = Timer.scheduledTimer(withTimeInterval: 0.25, repeats: true) { [weak self] _ in
            guard let self else { return }
            let elapsed = Date().timeIntervalSince(self.metrics.timestamp)
            self.isStale = elapsed > 1.0
        }
    }

    private func startMock() {
        connectionState = .mock
        mockTimer?.invalidate()
        var phase = 0.0
        mockTimer = Timer.scheduledTimer(withTimeInterval: 0.1, repeats: true) { [weak self] _ in
            guard let self else { return }
            phase += 0.15
            let rpm = Int(1400 + (sin(phase) * 0.5 + 0.5) * 4600)
            let tps = Int((sin(phase) * 0.5 + 0.5) * 85)
            self.metrics = EngineMetrics(rpm: rpm, coolantC: 83, voltage: 13.8, tps: tps)
            if self.isRecording {
                self.logger.log(self.metrics)
                self.loggedRows = self.logger.rowCount
            }
            self.isStale = false
        }
    }

    private func stopMock() {
        mockTimer?.invalidate()
        mockTimer = nil
    }
    
    func toggleRecording() {
        if isRecording {
            logger.stopSession()
            isRecording = false
        } else if let url = logger.startSession() {
            lastLogPath = url.path
            loggedRows = 0
            isRecording = true
        }
    }

}

extension HiSunBLEManager: CBCentralManagerDelegate {
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        if isMockMode { return }
        switch central.state {
        case .poweredOn:
            startScanningIfReady()
        case .poweredOff:
            connectionState = .poweredOff
        case .unauthorized:
            connectionState = .unauthorized
        default:
            connectionState = .scanning
        }
    }

    func centralManager(
        _ central: CBCentralManager,
        didDiscover peripheral: CBPeripheral,
        advertisementData: [String: Any],
        rssi RSSI: NSNumber
    ) {
        central.stopScan()
        self.peripheral = peripheral
        peripheral.delegate = self
        connectionState = .connecting
        central.connect(peripheral, options: nil)
    }

    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        connectionState = .connected
        peripheral.discoverServices([Self.serviceUUID])
    }

    func centralManager(
        _ central: CBCentralManager,
        didDisconnectPeripheral peripheral: CBPeripheral,
        error: Error?
    ) {
        self.peripheral = nil
        isStale = true
        if !isMockMode {
            startScanningIfReady()
        }
    }
}

extension HiSunBLEManager: CBPeripheralDelegate {
    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard error == nil, let services = peripheral.services else { return }
        for service in services where service.uuid == Self.serviceUUID {
            peripheral.discoverCharacteristics([Self.metricsUUID], for: service)
        }
    }

    func peripheral(
        _ peripheral: CBPeripheral,
        didDiscoverCharacteristicsFor service: CBService,
        error: Error?
    ) {
        guard error == nil, let characteristics = service.characteristics else { return }
        for char in characteristics where char.uuid == Self.metricsUUID {
            peripheral.setNotifyValue(true, for: char)
            peripheral.readValue(for: char)
        }
    }

    func peripheral(
        _ peripheral: CBPeripheral,
        didUpdateValueFor characteristic: CBCharacteristic,
        error: Error?
    ) {
        guard error == nil,
              characteristic.uuid == Self.metricsUUID,
              let data = characteristic.value,
              let decoded = EngineMetrics(data: data) else { return }

        metrics = decoded
        isStale = false

        if isRecording {
            logger.log(decoded)
            loggedRows = logger.rowCount
        }
    }
}
