# 10-Pin Scope
Debug/monitor tool for MIDI 2.0 data

## About

This is my third (at least) attempt at a MIDI 2.0 debugger/monitor tool.  

The original one (2018/19) focused on generating and parsing UMP messages, and was used for a 'plugfest' at NAMM 2019, and [shown to the public](https://www.youtube.com/watch?v=K2dAIvrI8zg) at the Audio Developer Conference (ADC) in London in 2019.

The second attempt (abandoned) was built around a pure C++ library for working with MIDI 2.0 data (including CI and Property Exchange), but collided with a job change, and the further away from it I got, the less I agreed with some of the design choices. 

Now here in late 2025, JUCE has added support for working with UMP data streams, and there's no rich debug/monitoring tool for MIDI 2.0 data, so I'm building the one that I wish existed.

## License

10-Pin Scope is source-available under the PolyForm Internal Use License 1.0.0, plus the additional permission in [LICENSE](LICENSE). In plain terms:

- You may clone, modify and build it for your own use, including in your own business, and for personal, educational and hobby use.
- You may not sell, sublicense or distribute it, as source or as a compiled app. That includes bundling it with hardware, software or other deliverables.
- Forking on GitHub is fine, as GitHub's terms allow. Publishing builds, or copies anywhere else, is not.
- Anything else needs a commercial license from tetrakite LLC: info@tetrakite.com.

Everything up to and including the `mit-final` tag is available under the MIT license.

Fonts, icons and libraries made by others have their own licenses: see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

This is a summary. If it differs from LICENSE, LICENSE applies.
