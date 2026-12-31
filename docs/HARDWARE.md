# Hardware Interface Guide

## ESP32-C6 to MT-05 ECU Connection

### Required Components
1. **ESP32-C6 Development Board** (Seeed Studio XIAO ESP32C6)
2. **UTD0423 Level Shifter** (for K-Line protocol level conversion)
3. **J1962 Diagnostic Connector** (OBD-II style connector)
4. **Automotive Wiring Harness** (for J1962 connection)

### Pin Configuration

#### ESP32-C6 Pin Assignment (GPIO1-GPIO7 for K-Line Interface)
```
ESP32-C6 Pin Assignment (Typical):

GPIO1 ──────► TX (Data Output to ECU)
GPIO2 ──────► RX (Data Input from ECU)
GPIO3 ──────► GND (System Ground)
+12V     ────► Power Input (via OBD connector or external supply)

Note: K-Line interface requires level shifting with UTD0423 transceiver
```

The actual mapping lives in `firmware/components/kline_protocol/include/kline_config.h`
(K-Line on UART1 on the C6, leaving UART0 for the debug console; placeholder
pins TX=GPIO2 / RX=GPIO3 until the XIAO ESP32C6 wiring is finalized — note
GPIO2 is a C6 strapping pin). Keep the table above in sync with it.

#### J1962 Connector Pinout (Standard OBD-II)
```
J1962 Connector:

Pin 1  ──────► +12V Power (Permanent, even with key off)
Pin 2  ──────► L-Line (Low Speed CAN, sometimes K-Line)
Pin 3  ──────► GND (Signal Ground - chassis ground with battery negative)
Pin 4  ──────► K-Line (ISO 9141-2 / KWP2000 Diagnostic Interface)
Pin 5  ──────► GND (Device Ground - signal return with source ground)
Pin 6  ──────► CAN-High (CAN H - Controller Area Network High, typically 2.5-3.5V)
Pin 7  ──────► CAN-Low (CAN L - Controller Area Network Low, typically 1.5-2.5V)
Pin 8  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 9  ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 10 ──────► GND (Diagnostic Ground - system diagnostic ground, often chassis ground)
Pin 11 ──────► J1850 Bus+ (J1850+ - SAE J1850 PWM Data Line+)
Pin 12 ──────► J1850 Bus- (J1850- - SAE J1850 PWM Data Line-, typically 2.5-3.5V)
Pin 13 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 14 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 15 ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 16 ──────► GND (System Ground - chassis ground with battery negative)
```

### Wiring Diagram

#### Basic ESP32-C6 to J1962 Connection
```
ESP32-C6          UTD0423 Transceiver          J1962 Connector
                                         

GPIO1 (TX)  ──────► IN+              Pin 4  K-Line
GPIO2 (RX)  ◄────── OUT-             Pin 5  GND
GND         ──────► GND              Pin 3  GND
+12V        ──────► +12V             Pin 9  +12V (switched)

Note: The UTD0423 transceiver converts ESP32-C6 UART levels to K-Line protocol
```

## Power Management Circuitry

### Automotive-Grade Power Supply Design
```
+12V (from OBD Connector) ──► [Fuse] ──► [TVS Diode] ──► [Reverse Polarity Protection]

                                        │
                                        ▼
                                  [Buck Converter]
                                  (12V to 5V)

                                        │
                                        ▼
                                   [LDO Regulator]
                                   (5V to 3.3V)

                                        │
                                        ▼
                                    ESP32-C6

Note: Automotive environment requires proper power conditioning for voltage spikes and noise
```

## Circuit Protection Components

### Essential Protection Circuitry
- **TVS Diode**: Transient voltage suppression for automotive voltage spikes (load dump protection)
- **Reverse Polarity Protection**: Diode or MOSFET-based reverse polarity protection
- **Filter Capacitors**: Decoupling capacitors (100nF + 10μF) for stable power supply
- **Common Mode Choke**: EMI filtering on K-Line and CAN lines (if applicable)

## Signal Level Considerations

### ESP32-C6 GPIO Characteristics
- **Operating Voltage**: 3.3V (not 5V tolerant)
- **GPIO Pins**: 2 general-purpose I/O pins for K-Line interface (TX/RX)
- **Logic Levels**: 3.3V for high signal, 0V for low signal
- **Current Limitation**: ESP32-C6 GPIO pins are limited to ~40mA max per pin

### Level Shifting Requirements
- **UTD0423 Transceiver**: Converts ESP32-C6 UART levels to K-Line protocol
- **K-Line Interface**: Typically operates at ~12V (automotive) but uses 5-bit encoding
- **Bidirectional Level Conversion**: ESP32-C6 TX → K-Line, K-Line → ESP32-C6 RX

## Hardware Debugging Points

### Test Point Recommendations
- **TP1**: ESP32-C6 3.3V Power Rail (check regulation stability)
- **TP2**: K-Line Signal (verify communication timing and signal integrity)
- **TP3**: GND (ground reference for oscilloscope measurements)

### Measurement Equipment
- **Oscilloscope**: For verifying K-Line signal timing and waveforms
- **Multimeter**: For power supply verification and continuity testing
- **Automotive Power Supply**: Bench power supply with current limiting for safe testing

## Fault Codes and Warning Lights

### Dashboard Warning Light Interface
The ESP32-C6 can interface with standard OBD-II warning lights through the diagnostic connector:

#### Standard OBD-II Pin Assignments for Warning Lights
```
Standard J1962 Connector warning light panel circuitry:

Pin 1  ──────► +12V Power (Permanent, even with key off)
Pin 2  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 3  ──────► GND (Signal Ground - chassis ground with battery negative)
Pin 4  ──────► K-Line (ISO 9141-2 / KWP2000 Diagnostic Interface)
Pin 5  ──────► GND (Device Ground - signal return with source ground)
Pin 6  ──────► CAN-High (CAN H - Controller Area Network High, typically 2.5-3.5V)
Pin 7  ──────► CAN-Low (CAN L - Controller Area Network Low, typically 1.5-2.5V)
Pin 8  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 9  ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 10 ──────► GND (Diagnostic Ground - system diagnostic ground, often chassis ground)
Pin 11 ──────► J1850 Bus+ (J1850+ - SAE J1850 PWM Data Line+)
Pin 12 ──────► J1850 Bus- (J1850- - SAE J1850 PWM Data Line-, typically 2.5-3.5V)
Pin 13 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 14 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 15 ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 16 ──────► GND (System Ground - chassis ground with battery negative)
```

### Dashboard warning light circuit connections:

#### Standard pinout from J1962 connector:
```
Pin 1  ──────► +12V Power (Permanent, even with key off)
Pin 2  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 3  ──────► GND (Signal Ground - chassis ground with battery negative)
Pin 4  ──────► K-Line (ISO 9141-2 / KWP2000 Diagnostic Interface)
Pin 5  ──────► GND (Device Ground - signal return with source ground)
Pin 6  ──────► CAN-High (CAN H - Controller Area Network High, typically 2.5-3.5V)
Pin 7  ──────► CAN-Low (CAN L - Controller Area Network Low, typically 1.5-2.5V)
Pin 8  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 9  ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 10 ──────► GND (Diagnostic Ground - system diagnostic ground, often chassis ground)
Pin 11 ──────► J1850 Bus+ (J1850+ - SAE J1850 PWM Data Line+)
Pin 12 ──────► J1850 Bus- (J1850- - SAE J1850 PWM Data Line-, typically 2.5-3.5V)
Pin 13 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 14 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 15 ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 16 ──────► GND (System Ground - chassis ground with battery negative)
```

### Warning light circuit connections:

#### Standard pinout from J1962 connector:
```
Pin 1  ──────► +12V Power (Permanent, even with key off)
Pin 2  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 3  ──────► GND (Signal Ground - chassis ground with battery negative)
Pin 4  ──────► K-Line (ISO 9141-2 / KWP2000 Diagnostic Interface)
Pin 5  ──────► GND (Device Ground - signal return with source ground)
Pin 6  ──────► CAN-High (CAN H - Controller Area Network High, typically 2.5-3.5V)
Pin 7  ──────► CAN-Low (CAN L - Controller Area Network Low, typically 1.5-2.5V)
Pin 8  ──────► L-Line (Low Speed CAN, sometimes used as K-Line)
Pin 9  ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 10 ──────► GND (Diagnostic Ground - system diagnostic ground, often chassis ground)
Pin 11 ──────► J1850 Bus+ (J1850+ - SAE J1850 PWM Data Line+)
Pin 12 ──────► J1850 Bus- (J1850- - SAE J1850 PWM Data Line-, typically 2.5-3.5V)
Pin 13 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 14 ──────► CAN-Termination (CAN Termination - enables CAN bus termination resistor, often 120Ω)
Pin 15 ──────► +12V Power (Switched via main relay, often switched on with ignition)
Pin 16 ──────► GND (System Ground - chassis ground with battery negative)
```