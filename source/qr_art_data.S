/* qr_art_data.S -- the picture in the bars, built in: art/sides.rgba, 597x335 RGBA
 * (made from art/sides.png). MIT.
 */
  .section .rodata
  .balign 4
  .global qr_art
qr_art:
  .incbin "art/sides.rgba"
