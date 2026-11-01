# quadropusrampage_nx release completion list

The source list for release notes.

Process:
1. Add finished work under "Ready for changelog", one concise, player-facing
   line each, once it has been tested on hardware.
2. When cutting a release, move the shipped lines into the release notes and
   under the release's heading below.
3. Keep what is not done under "Carry forward".

## Ready for changelog

Nothing yet.

## Released

Nothing yet. The first release, 0.1.0, waits for a run on hardware.

## Carry forward

- [ ] Quadropus Rampage 100.0.28 starts and plays on hardware: nothing past the
      libraries' constructors has run yet, on any build.
- [ ] The picture, sound, saves, HOME and sleep.
- [ ] The controller: the game's own gamepad support, the layout on screen
      against the buttons (`swap_a_b` in config.ini swaps A and B).
- [ ] The touch screen.
- [ ] Docked 1080p, a Pro Controller and a detached pair of Joy-Cons.
- [ ] The store and the account screens offline.
- [ ] Builds with Google Play's protection (100.0.41) are refused on purpose
      (NOTES.md).
