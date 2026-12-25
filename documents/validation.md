# Validation

Programs from outside that were tried, and what was seen.

On 25th December 2026, when it was moved to the reference design, the 283 programs that the owner has were each loaded and run for 1,500 frames (30 seconds) with the emulator before and after, and one in ten again as NTSC. **All the memory, the picture's memory and the registers were the same in every one.**

They are nearly all BASIC, and in Dutch. 277 were then run by `runtests.py`. They all start, but for :

| Program | What was seen |
| --- | --- |
| `F&MDiskmonitor`, `Maze Race`, `Print Kalender 84` | `ERR CODE 62` : they want a card in the expansion box |
| `GetYourGadget-Disk`, `Kleine letters data programma`, `Shape lader` | They aren't `.comx` files, though they are called that |
| The other three | Two of type 6, which want F&M BASIC, and one of data |

They were left at their first screens. No game was played by hand.
