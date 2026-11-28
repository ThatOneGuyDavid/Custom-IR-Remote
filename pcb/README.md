<h1>Building the custom IR remote PCB</h1>
<p>The custom board puts the eight switches, IR emitter, coin-cell holder, and XIAO SAMD21 on one 134 × 22.5 mm PCB. Hold it component-side up with the emitter at the top and the XIAO at the bottom. The drawings describe the PCB design. The hardware tests in the main post were performed on the perfboard prototype.</p>

<p><a href="assembly.pdf">Assembly drawing</a> · <a href="schematic.pdf">Schematic</a> · <a href="fabrication.pdf">Fabrication drawing</a></p>

<p><a href="https://thatoneguydavid.github.io/Custom-IR-Remote/" aria-label="Open the interactive 3D assembly"><img src="assembled-board.png" alt="Complete 3D assembly with the XIAO installed, eight switches, the coin-cell holder, and the IR LED pointing forward."></a></p>
<p><a href="ir-remote-3d.zip">Download the STEP assembly and offline 3D viewer</a>. Extract the ZIP and open <code>view.html</code> to rotate the board, or import <code>IR-remote.step</code> into CAD. The assembly uses the Gerber outline, drill locations, component footprints, and a provisional 5 mm IR LED.</p>

<p><img src="component-side.png" width="420" alt="Angled CAD view of the component side showing eight switches in two columns, the coin-cell holder, and the empty XIAO footprint."></p>
<p><em>I rendered the board in Altium. The XIAO SAMD21 mounts at MD1 below the battery holder. That footprint appears empty because I didn’t have a 3D model for the module.</em></p>

<h2>Ordering the bare board</h2>
<p>Upload the <a href="ir-remote-fabrication.zip">Gerber and NC drill ZIP</a> to the board manufacturer. Select two-layer FR-4, 0.8 mm nominal thickness, black solder mask, and white top legend. The fabrication drawing specifies FR-4 with Tg ≥170 °C.</p>
<p>In the upload preview, assign GM10 to the board outline and check for a 134 × 22.5 mm rectangle. GTL and GBL are top and bottom copper, GTS and GBS are top and bottom solder mask, GTO is the top legend, and GTP is the top stencil paste layer. The DRL file contains 41 plated through holes: 23 at 0.20 mm, 14 at 1.00 mm, two at 1.10 mm, and two at 1.60 mm.</p>

<h2>Parts and placement</h2>
<table>
<thead><tr><th>Reference</th><th>Part</th><th>Placement or connection</th></tr></thead>
<tbody>
<tr><td>MD1</td><td>Seeed Studio XIAO SAMD21</td><td>At the bottom end. Match the module’s 5V and GND pins to footprint pins 14 and 13.</td></tr>
<tr><td>SW1–SW8</td><td>8 × TL3315NF250Q tactile switch</td><td>Two columns of four. Each switch grounds one input when pressed.</td></tr>
<tr><td>BT1</td><td>79523141 coin-cell holder, CR2032 cell</td><td>Below the switches. Match the positive terminal to VCC_BATT.</td></tr>
<tr><td>D1</td><td>IR LED, part number TBD</td><td>At the emitter end. Anode on pad 2 (VCC_BATT), cathode on pad 1 (toward R1).</td></tr>
<tr><td>Q1</td><td>Diodes Incorporated 2N7002DW-7-F, dual N-channel MOSFET (SOT-363)</td><td>Drain on pin 3 to R1, source on pin 4 to ground, gate on pin 5 to R2. <a href="https://www.diodes.com/datasheet/download/2N7002DW.pdf">Q1 datasheet</a></td></tr>
<tr><td>R1 / R2 / R3</td><td>TBD / 100 Ω / 100 kΩ, 0402 imperial (1005 metric)</td><td>LED series resistor / gate resistor / D10 pull-down, respectively.</td></tr>
</tbody></table>
<p>The resistor land patterns are consistent with 0402 imperial (1.0 × 0.5 mm). The schematic shows 330 Ω at R1. Its final value is pending selection of the IR LED.</p>

<h2>Assembly</h2>
<ol>
<li>Use the fabrication drawing to check the bare board. It specifies two copper layers, 0.791 mm overall thickness (±10%), black solder mask, and white legend. All components mount on the top side.</li>
<li>With the battery out, fit R1–R3 and Q1 at the emitter end. Check Q1’s pin orientation against the schematic before soldering. Fit the eight switches using the top-side assembly view.</li>
<li>Fit D1, BT1, and MD1. Before applying power, check D1 polarity, battery-holder polarity, and continuity from BT1 positive to MD1 pin 14. Check for a short between VCC_BATT and ground.</li>
</ol>

<h2>Button check</h2>
<p>The two columns below follow the physical PCB from the emitter toward the battery holder. Each entry shows the switch reference, XIAO pin, and function in the custom PCB firmware.</p>
<table>
<thead><tr><th>Left button</th><th>Right button</th></tr></thead>
<tbody>
<tr><td>SW1 · D2 · Play / Pause</td><td>SW5 · D3 · Receiver input</td></tr>
<tr><td>SW2 · D1 · Previous track</td><td>SW6 · D4 · Next track</td></tr>
<tr><td>SW3 · D0 · Previous disc</td><td>SW7 · D5 · Next disc</td></tr>
<tr><td>SW4 · D7 · One disc / All discs</td><td>SW8 · D6 · Shuffle</td></tr>
</tbody></table>

<h2>First power-up and firmware</h2>
<p>The custom PCB builds use the pin assignments above. Hardware testing is pending board delivery. The <code>remote</code> and <code>battery</code> builds are for the perfboard prototype.</p>
<ol>
<li>Leave the CR2032 out for USB programming and wired testing. The schematic connects the holder directly to the XIAO’s 5V pin.</li>
<li>From the repository’s <code>firmware</code> directory, run <code>pio run -e xiao -t upload</code>, then <code>pio device monitor -b 115200</code>. Press each switch once and match its press and release reports to the pins above.</li>
<li>Close the monitor and upload the wired debug build with <code>pio run -e pcb_v1_debug -t upload</code>. Reopen the monitor. Aim the emitter at the equipment and press the buttons. Sending a digit from 0 through 7 tests the IR command for the corresponding pin independently of its switch.</li>
<li>Close the monitor and upload <code>pio run -e pcb_v1_battery -t upload</code>. Disconnect USB, install the CR2032, and test the first press after idle. This build disables USB. Remove the cell before reconnecting USB.</li>
</ol>
<p>After about five seconds with the buttons released, periodic scans stop. D0–D6 can each wake the remote and send their assigned command on the first press. D5 (Next disc) and D7 (One disc / All discs) share an interrupt line, so D7 works during the active window. To bench-test wake, let the remote sit idle before testing each button individually.</p>
<p>The V1 battery firmware remembers the last receiver input it sent. After standby, the first Input press selects CD if the last selection was TV. After CD, Phono, or DVD, it selects TV. This also works when another button wakes the remote first. Further Input presses while awake follow CD → TV → Phono → DVD → CD. After a battery change or reset, the first Input press selects CD.</p>
