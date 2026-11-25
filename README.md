# tickchanger

This is mod for changing the hardcoded tickrate of Counter Strike 2.
The tickrate can be adjusted to any arbitrary value.

## Build

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

There are also prebuilt binaries in the Releases.

## Ban risk

When you use this mod you agree to only run this mod through the launcher provided, as this launcher launches the game in `-insecure` mode for you.

You also run this mod in your own risk, if you get banned from using it, i'm not responsible, the game running in `-insecure` mode does not run VAC, and you should not be banned, but if you use a third party DLL injector and get banned thats not my problem.

## Updates

When Counter Strike 2 updates, the offsets are bound to break most of the time, when it updates, just grab `offsets.json` from the releases and replace it, unless the release says otherwise.

## Linux

While I daily drive Linux, I did not want to make this a Linux exclusive mod nor did I want to port it to Windows/Linux.

It should work fine under wine. Infact the servers on https://csgoau.org are running under wine.

## LLM Use

The CS2 reverse engineering was done manually with minimal LLM usage.
[me complaining on twitter](https://x.com/Hzkqii/status/2108862568882454690)

Most of the C++ boilerplate, launcher UI, and refactoring around those findings was written/assisted with LLMs and reviewed/tested by hand.

## License

GNU General Public License v3.0, see [LICENSE.md](LICENSE.md).

Author: HybridKernel (`admin@hzqki.me`), [CSGOAU](https://github.com/Hzqkii)
