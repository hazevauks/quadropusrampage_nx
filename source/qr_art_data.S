/* qr_art_data.S -- the picture in the bars, built in: art/sides.rgb, 960x1080
 * RGB, its left half the picture's left edge and its right half the right edge
 * (art/sides.jpg is the same, to look at). MIT.
 */
  .section .rodata
  .balign 4
  .global qr_art
qr_art:
  .incbin "art/sides.rgb"
