# GainZero2

GainZero2 is a transparent JUCE 8 VST3 peak-reference and gain-staging assistant.

## Current feature set

- **Manual Intelligent:** choose one instance as Kick for a Reference Group. Other instances in that group compare their own input peak against the shared Kick.
- **Sidechain:** route the real Kick signal to each instance's auxiliary **Kick Sidechain** input. Every element compares against the sidechain signal received by that instance.
- **Compare All:** view the live peak, target and deviation for all ten elements.
- **Individual Focus:** view one selected element with a large meter, target and deviation.
- **Reference Groups 1–16:** separate unrelated mixes inside the same DAW process.
- **Transparent metering:** the main audio signal is measured and passed through without intentional gain, EQ, dynamics or other processing.
- **Stale-data protection:** meter readings stop being presented as live after 1.2 seconds without a new audio update.
- **State recall:** operation mode, view, element and reference group are stored by the DAW.
- **Neon dashboard UI:** charcoal background, GAINZERO branding, green/cyan/magenta/yellow element colours, live comparison graph, stereo L/R meter and clickable element sidebar.
- **Resizable editor:** maintains a 3:2 aspect ratio, with a default size of 1200 × 800, minimum 960 × 640 and maximum 1920 × 1280.

## UI and window size

The editor can be resized from the plugin window edge in a host that supports VST3 editor resizing. The 3:2 aspect ratio is preserved so the graph, dual peak meter and element list remain aligned. The element sidebar can be clicked directly to change the selected element; the Element selector dropdown remains available as well.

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

These are GainZero2 starting values for initial balancing. **They are not represented as the official Freakaholics table.** The Freakaholics reference page could not be verified in this build session. The values for Open Hat / Perc and Ad-libs are practical starting assumptions; always finish the balance by listening. The targets are intentionally fixed in the UI and can be replaced in a future revision when the exact reference table is supplied.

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

Sidechain mode measures the actual auxiliary input. It does not synthesize a Kick reference.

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
- Inter-instance peak communication uses atomics and is local to the DAW process.
- The UI polls at 30 Hz; audio processing does not wait for the UI.
- Automated model tests cover target calculations, dBFS conversion, registry mode separation and sidechain reference storage.
- A successful CI build confirms compilation and automated model tests. It does not replace a DAW-host compatibility check.
