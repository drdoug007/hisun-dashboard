import SwiftUI

struct DashboardView: View {
    @State private var ble = HiSunBLEManager()

    var body: some View {
        ScrollView {
            VStack(spacing: 16) {
                headerBar

                // RPM Tachometer
                VStack(spacing: 8) {
                    Text("ENGINE SPEED")
                        .font(.caption.weight(.semibold))
                        .foregroundStyle(.secondary)

                    Gauge(value: Double(ble.metrics.rpm), in: 0...8000) {
                        Text("RPM")
                    } currentValueLabel: {
                        Text("\(ble.metrics.rpm)")
                            .font(.system(size: 44, weight: .bold, design: .rounded))
                            .monospacedDigit()
                    }
                    .gaugeStyle(.accessoryCircular)
                    .tint(rpmGradient)
                    .scaleEffect(2.4)
                    .frame(height: 170)
                }
                .frame(maxWidth: .infinity)
                .padding()
                .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 16))
                .opacity(ble.isStale ? 0.45 : 1.0)

                // Secondary Metrics Grid
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 150), spacing: 12)], spacing: 12) {
                    MetricCard(
                        title: "Coolant",
                        value: "\(ble.metrics.coolantC) °C",
                        systemImage: "thermometer.medium",
                        accent: ble.metrics.coolantC >= 100 ? .red : .green
                    )

                    MetricCard(
                        title: "Battery",
                        value: String(format: "%.1f V", ble.metrics.voltage),
                        systemImage: "battery.100percent",
                        accent: ble.metrics.voltage < 12.2 ? .orange : .blue
                    )

                    VStack(alignment: .leading, spacing: 8) {
                        Label("Throttle (TPS)", systemImage: "gauge.with.dots.needle.67percent")
                            .font(.caption.weight(.semibold))
                            .foregroundStyle(.secondary)
                        Text("\(ble.metrics.tps)%")
                            .font(.title.weight(.bold).monospacedDigit())
                        ProgressView(value: Double(ble.metrics.tps), total: 100)
                            .tint(.cyan)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding()
                    .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 16))
                }
                .opacity(ble.isStale ? 0.45 : 1.0)
            }
            .padding()
        }
        .navigationTitle("HiSun Sector 250")
    }

    private var headerBar: some View {
        HStack(spacing: 12) {
            Circle()
                .fill(statusColor)
                .frame(width: 10, height: 10)

            Text(ble.isStale && ble.connectionState == .connected ? "Stale Data (>1s)" : ble.connectionState.rawValue)
                .font(.subheadline.weight(.medium))

            Spacer()

            Toggle("Mock", isOn: $ble.isMockMode)
                .toggleStyle(.switch)
                .labelsHidden()
            Text("Mock")
                .font(.caption)
                .foregroundStyle(.secondary)

            Button("Reconnect") {
                ble.reconnect()
            }
            .buttonStyle(.bordered)
            .controlSize(.small)
            .disabled(ble.isMockMode)
            
            Button(ble.isRecording ? "Stop (\(ble.loggedRows))" : "Record CSV") {
                ble.toggleRecording()
            }
            .buttonStyle(.borderedProminent)
            .tint(ble.isRecording ? .red : .blue)
            .controlSize(.small)
        }
        .padding(.horizontal, 12)
        .padding(.vertical, 8)
        .background(.quaternary.opacity(0.4), in: Capsule())
    }

    private var statusColor: Color {
        if ble.isMockMode { return .purple }
        if ble.connectionState == .connected {
            return ble.isStale ? .orange : .green
        }
        return ble.connectionState == .scanning ? .yellow : .red
    }

    private var rpmGradient: Gradient {
        Gradient(colors: [.green, .yellow, .red])
    }
}

private struct MetricCard: View {
    let title: String
    let value: String
    let systemImage: String
    let accent: Color

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Label(title, systemImage: systemImage)
                .font(.caption.weight(.semibold))
                .foregroundStyle(.secondary)
            Text(value)
                .font(.title.weight(.bold).monospacedDigit())
                .foregroundStyle(accent)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding()
        .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 16))
    }
}
