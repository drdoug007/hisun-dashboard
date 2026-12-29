import Foundation

final class TelemetryLogger {
    private(set) var isRecording = false
    private(set) var currentFileURL: URL?
    private(set) var rowCount = 0

    private var fileHandle: FileHandle?

    private let filenameFormatter: DateFormatter = {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.dateFormat = "yyyy-MM-dd_HH-mm-ss"
        return f
    }()

    func startSession() -> URL? {
        guard !isRecording else { return currentFileURL }

        let dirURL: URL
        #if os(macOS)
        dirURL = FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("hisun-logs", isDirectory: true)
        #else
        dirURL = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("hisun-logs", isDirectory: true)
        #endif

        do {
            try FileManager.default.createDirectory(at: dirURL, withIntermediateDirectories: true)

            let stamp = filenameFormatter.string(from: Date())
            let url = dirURL.appendingPathComponent("hisun-\(stamp).csv")

            let header = "timestamp_ms,rpm,tps_pct,o2_volts,stft_pct,ltft_pct,coolant_temp_c,battery_volts\n"
            try header.write(to: url, atomically: true, encoding: .utf8)

            fileHandle = try FileHandle(forWritingTo: url)
            fileHandle?.seekToEndOfFile()
            currentFileURL = url
            rowCount = 0
            isRecording = true
            return url
        } catch {
            print("TelemetryLogger start failed: \(error)")
            return nil
        }
    }

    func log(
        _ metrics: EngineMetrics,
        o2Volts: Double = 0.45,
        stftPct: Double = 0.0,
        ltftPct: Double = 0.0
    ) {
        guard isRecording, let fileHandle else { return }
        let timestampMs = Int64(metrics.timestamp.timeIntervalSince1970 * 1000)
        let line = String(
            format: "%lld,%d,%d,%.3f,%.1f,%.1f,%d,%.1f\n",
            timestampMs,
            metrics.rpm,
            metrics.tps,
            o2Volts,
            stftPct,
            ltftPct,
            metrics.coolantC,
            metrics.voltage
        )
        if let data = line.data(using: .utf8) {
            fileHandle.write(data)
            rowCount += 1
        }
    }

    func stopSession() {
        try? fileHandle?.close()
        fileHandle = nil
        isRecording = false
    }
}
