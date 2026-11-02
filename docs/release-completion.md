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

### 0.1.0

Tested on hardware, handheld:

- [x] Quadropus Rampage 100.0.28 runs from the player's own APK, with sound.
- [x] The game's own gamepad support in play.
- [x] The game's own pointer in the menus: a controller alone can use them.
- [x] A picture in the black bars around the game.
- [x] The touch screen in the menus.

Shipped without a run on hardware:

- [ ] The pointer on the death screen.

## Carry forward

- [ ] Saves, HOME and sleep: not yet seen in a log.
- [ ] The layout on screen against the buttons (`swap_a_b` in config.ini swaps A
      and B).
- [ ] The touch screen in play, now that the game always sees a gamepad.
- [ ] Docked 1080p, a Pro Controller and a detached pair of Joy-Cons.
- [ ] The store and the account screens offline.
- [ ] Builds with Google Play's protection (100.0.41) are refused on purpose
      (NOTES.md).
