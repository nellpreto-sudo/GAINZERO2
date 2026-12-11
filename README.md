# GainZero2

GainZero2 is a transparent JUCE 8 VST3 peak-reference and gain-staging assistant.

## Current feature set

- **Manual Intelligent:** choose one instance as Kick for a Reference Group. Other instances in that group compare their own input peak against the shared Kick.
- **Sidechain:** route the real Kick signal to each instance's auxiliary **Kick Sidechain** input. Every element compares against the sidechain signal received by that instance.
- **Compare All:** view all ten elements, with peak hold, fixed target, deviation and target-hit indicator.
- **Individual Focus:** view one selected element with a large meter, target, deviation and target-hit indicator.
- **Reference Groups 1–16:** separate unrelated mixes inside the same DAW process.
- **Peak Hold:** every element and the local stereo meter retain the highest measured peak since the last reset. Fast changes and silent blocks do not make the numeric readouts jump down.
- **One-click reset:** **RESET PICOS** clears peak holds for the currently selected mode and Reference Group across all GainZero2 instances in that group. Other Reference Groups and modes stay untouched.
- **Solo-safe display:** if a track stops receiving audio because another track is soloed, its last measured peak and target stay visible (dimmed as held data) instead of disappearing or being replaced with silence. A track that has never produced a measurable signal cannot show a previous peak.
- **Target-hit lights:** pulsing green status lights turn on when the held element peak is within ±1.0 dB of its calculated target.
- **Resizable editor:** 3:2 aspect ratio, default size 1080 × 720 (75%), minimum 900 × 600 and maximum 1800 × 1200. Use the UI SIZE menu or drag the plugin window edge in a host that supports VST3 editor resizing.
- **Transparent metering:** the main audio signal is measured and passed through without intentional gain, EQ, dynamics or other processing.
- **State recall:** operation mode, view, element and reference group are stored by the DAW.

## UI and window size

The neon dashboard uses a charcoal background, GAINZERO branding, green/cyan/magenta/yellow element colours, a comparison graph, stereo L/R peak meter and clickable element sidebar.

Choose a scale from 65% to 125% using the **UI SIZE** control, or drag the resize handle to set a custom size. The 3:2 aspect ratio is preserved so the graph, meter and element list remain aligned.

## Elements

1. Kick
2. 808 / Bass
3. Snare / Clap
4. Hi-hat
5. Open Hat / Perc
6. Lead Vocal
7. Backing Vocals
8. Ad-libs
9. Keys / Melody
10. Pads / FX

## Factory starting targets

The included fixed **Trap / Hip-Hop Starting Profile** uses offsets relative to the Kick:

| Element | Offset |
|---|---:|
| Kick | 0 dB |
| 808 / Bass | -3 dB |
| Snare / Clap | -1 dB |
| Hi-hat | -8 dB |
| Open Hat / Perc | -10 dB |
| Lead Vocal | +4 dB |
| Backing Vocals | -7 dB |
| Ad-libs | -4 dB |
| Keys / Melody | -3 dB |
| Pads / FX | -11 dB |

These are GainZero2 starting values for initial balancing. **They are not represented as the official Freakaholics table.** The values for Open Hat / Perc and Ad-libs are practical starting assumptions; always finish the balance by listening. The targets are intentionally fixed in the UI and can be replaced in a future revision when the exact reference table is supplied.

## Peak Hold workflow

1. Play the mix so each channel records its peak.
2. Switch tracks to Solo as needed. Previously measured channels remain visible while their input is silent or excluded by Solo.
3. The green pulsing lamp means the held peak is within ±1.0 dB of the target.
4. Click **RESET PICOS** once to clear the held readings for the selected mode and Reference Group and start a fresh measurement pass. Other groups are not affected.

Peak Hold shows the highest peak captured since reset, not a continuously falling instantaneous meter. The green target indicator therefore evaluates the retained peak against the target.

## Routing

### Manual Intelligent

1. Insert GainZero2 on each track you want to meter.
2. Set the same Reference Group on all instances that belong to one mix.
3. Set the Kick track's instance to **Kick**.
4. Assign the remaining instances to their matching element names.
5. Keep exactly one instance assigned to each element in a given Reference Group.

### Sidechain

1. Insert GainZero2 on each track you want to meter.
2. Set **Sidechain** as Operation and choose a Reference Group.
3. Route the Kick track to the plugin's auxiliary **Kick Sidechain** input on each instance.
4. Assign each instance to its matching element.
5. Confirm the host exposes and feeds the sidechain input; without it the target remains unavailable.

Sidechain mode measures the actual auxiliary input and holds its highest received peak. It does not synthesize a Kick reference.

## Build

Requirements:

- CMake 3.22+
- C++17 compiler
- Git
- Internet access on first configure (JUCE 8.0.4 is fetched by CMake)

\`\`\`bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GainZero2_VST3
\`\`\`

The generated VST3 bundle is normally located under:

\`build/GainZero2_artefacts/Release/VST3/GainZero2.vst3\`

## Continuous integration

The GitHub Actions workflow builds and tests Windows x64 and macOS universal VST3 targets. Downloadable bundles appear under the **Artifacts** section of a successful workflow run.

## Engineering notes

- \`processBlock\` does not allocate, take locks, perform file I/O, or log.
- Inter-instance peak communication and group-scoped peak-hold resets use atomics and are local to the DAW process.
- The UI polls at 30 Hz; audio processing does not wait for the UI.
- Model tests cover target calculations, dBFS conversion, mode isolation, peak maximum retention, silence handling and one-click reset.
- A successful CI build confirms compilation and automated model tests. It does not replace a DAW-host compatibility check.
