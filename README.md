# Syd Drums

A six-channel drum synthesizer plugin. Every sound is built from three parts: a tone (the body), filtered noise and a click for the attack. No samples.

Syd Drums is an independent project. Its sound engine is modelled on the behaviour of the Nord Drum 2, and it is not affiliated with or endorsed by Clavia DMI AB. "Nord" and "Nord Drum" are trademarks of Clavia DMI AB.

## Status

In development. Only the sound engine core and a command-line renderer exist so far; there is no plugin yet.

```
cmake -S . -B build
cmake --build build -j 6
./build/syd_tests
```

## Ableton Live and Push

[Syd Drums Rack](ableton/README.md) is a Drum Rack preset for Ableton Live 12.4 that plays the six channels of Syd Drums from six pads.

## License

GNU Affero General Public License v3.0, see [LICENSE](LICENSE).
