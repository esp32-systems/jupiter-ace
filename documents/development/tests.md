# The tests

`python3 source/tests/ace/run.py` needs `build/ace`, and nothing else. It runs on the PC, and GitHub runs it too. It checks :

- Memory, its copies, and how much Forth finds.
- That the Z80 waits where it should.
- Every pixel of a picture, black and white and with the colour board.
- The pitch of `BEEP` and of the AY-3-8910.
- Typing every character.
- Saving at once and as waves, which must be the same, and loading at once, as waves, from a recording and from a poor one.
- That waiting for a key doesn't turn the tape.
- The joysticks.
