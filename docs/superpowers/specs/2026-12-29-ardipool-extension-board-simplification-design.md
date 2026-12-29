# ArduiPool extension board schematic simplification

Date: 2026-12-29

Status: architecture validated in chat, awaiting review before implementation planning

## 1. Objective and scope

Simplify `wiring/ardipool/extensionBoard.kicad_sch` and its coordinated PCB by replacing the TXS0108E + 74HC125 relay driver chain with a single 74HCT125 buffer and removing redundant output pull-ups.

The approved approach is **Approach 2 — Balanced**. Relay-off behaviour during reset and power transitions is a fixed safety constraint. Other interfaces and module choices may change only through this reviewed design.

Out of scope:

- removal of the J11 analogue terminal;
- changes to the power supply, fuse, diode, or regulator;
- firmware changes;
- fabrication or ordering authorisation.

## 2. Current baseline

KiCad 10.0.9 reports **0 ERC violations** for the current schematic.

The schematic contains **29 unique components and 48 nets**, excluding power symbols. The relay path is:

```text
MCP23017 GPA0..GPA3
  -> TXS0108E A1..A4 / B1..B4
  -> 74HC125 inputs with R8..R11 pull-ups
  -> 74HC125 outputs with R4..R7 pull-ups
  -> J12 IN1..IN4
```

J4 and J5 are the two schematic representations of the single TXS0108E breakout module.

## 3. Approved architecture

- Remove **J4, J5**, and **R4–R7**.
- Change **U1** to **SN74HCT125N**, retaining the DIP-14 socket and **C3** decoupling.
- Connect MCP23017 **GPA0–GPA3** directly to U1 inputs **2, 5, 9, 12**.
- Retain **R8–R11 = 10 kΩ** as input pull-ups to `VIN_5V`.
- Ground U1 OE pins **1, 4, 10, 13**.
- Connect U1 **VCC pin 14** to `VIN_5V` and **GND pin 7** to ground.
- Connect U1 outputs **3, 6, 8, 11** to **J12 IN1–IN4**.

The resulting relay path is:

```text
MCP23017 GPA0..GPA3
  -> 74HCT125 inputs with R8..R11 pull-ups
  -> 74HCT125 outputs
  -> J12 IN1..IN4
```

Expected result: **23 unique schematic components**. The physical BOM loses the TXS0108E module and four resistors; U1 changes from `SN74HC125N` to `SN74HCT125N`.

## 4. Electrical rationale and risks

TI specifies the SN74HCT125 with:

- supply range **4.5–5.5 V**;
- **VIH ≥ 2.0 V** and **VIL ≤ 0.8 V**, compatible with 3.3 V MCP23017 outputs;
- output drive rating of **±6 mA**.

The ±6 mA rating equals the project's maximum relay-input current. This leaves no design margin by itself, so per-channel current and relay thresholds must be measured on the prototype. If the requirement cannot be met with adequate margin, stop and revise the component selection rather than silently substituting another part.

During MCP23017 reset or high-impedance operation, R8–R11 hold the U1 inputs high and the U1 outputs keep the active-low relay inputs off. Grounding OE keeps the buffer enabled. During board power-off, the relay supply and buffer supply collapse together.

## 5. Files and deliverables

Expected coordinated changes:

- `wiring/ardipool/extensionBoard.kicad_sch`
- `wiring/ardipool/extensionBoard.kicad_pcb`
- any required symbol or footprint updates under `wiring/ardipool/symbols/` and `wiring/ardipool/footprints/`
- schematic and ordering BOM exports under `wiring/ardipool/fabrication/`
- `docs/hardware/ardipool-communication-board/README.md`
- `docs/hardware/ardipool-communication-board/wiring.md`
- `docs/hardware/ardipool-communication-board/assembly.md`
- `docs/hardware/ardipool-communication-board/testing.md`
- `docs/hardware/ardipool-communication-board/bom.md`

Existing user changes in the working tree must not be overwritten or included accidentally.

## 6. Validation requirements

- KiCad ERC reports **0 violations**.
- KiCad DRC reports no blocking violations.
- Netlist comparison contains only the intended component, value, and connectivity changes.
- BOM exports reflect removal of J4/J5 and R4–R7 and the U1 value change.
- Prototype measurements confirm:
  - no relay switching during controller reset, MCP reset, power-on, or power-off;
  - `VIN_5V` at U1 pin 14 remains within the 74HCT125 operating range under relay load;
  - GPA high/low levels satisfy U1 input thresholds;
  - each relay channel remains within **≤ 6 mA**, with measured margin recorded;
  - U1 output high/low levels correctly turn each relay off/on.

All existing fabrication gates remain closed until their required evidence is recorded.
