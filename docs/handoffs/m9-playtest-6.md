# Playtest 6: adjustments as layers (9.17)

Built 2026-12-22, checked by tests and by screenshots (Graphite, 150%); nothing below has been tried by hand. Open a MIDI clip with a dozen notes and press **P** if Properties isn't showing.

**Try it**
1. **Tweak, then change your mind.** Add Humanize and drag Timing around for a while, with the song playing. Press its round arrow. *The notes are exactly where they started, in one press.*
2. **Come back later.** Turn Velocity's *Add* up, do something else in the panel, then change *Add* again. *It moves from the notes as they were, not on top of the last change.*
3. **Two on the same notes.** Add Transpose too, then remove Velocity from its ••• menu. *The notes keep the Transpose and get their own velocities back.* Drag one title above the other: the order they work in changes.
4. **Move a note by hand** under Transpose, then under Quantize with *Starts* at 100%. *Under Transpose it stays where you put it. Under Quantize it goes back to a line.*
5. **Humanize's − and +.** Turn off − beside Timing. *Notes are only late.* Turn off + too: *− comes back on.*
6. **Move a note by hand under Mirror.** It goes the other way, because your move lands under the flip. Right, or a surprise? (With Reverse on *Pitch only*, a pitch you change shows on the note at the other end.)

**My choices, yours to change (DRAFT)**
- **a. Which adjustments show:** with nothing selected, every one on the clip; with notes selected, only those on these notes. Selecting other notes shows a fresh one for them. Clear, or confusing?
- **b. Notes you add later aren't adjusted:** drawn, pasted or recorded notes stay as placed. To include them, select them along with one that's already in it, then ••• ▸ *Act on the selected notes*.
- **c. The eye** on a title turns the adjustment off and on. Point at a title and its notes light up in white. Do both read?
- **d. *Make permanent*** (•••) keeps the notes as they are and lets the adjustment go. The ones above it on the same notes go too, and the menu says so.
- **e. *Act on the selected notes*** moves an adjustment to other notes. Is that the name you'd look for?
- **f. Two of the same kind** (two Velocities) fold and open together.
- **g. A quantized clip moved off the grid** keeps its notes as they are until you next edit something in it; then they go to the song's grid again. Should they keep the feel of where they were instead?

**On the Mac: the tools' pointers.** In the Notes panel press D, C, E and V with the mouse over the notes, without moving it. The pointer should change at once to the pencil, the blade, the eraser and back to the arrow, and act at the pencil's point, the blade's middle and the eraser's edge.

**On the Mac: the trackpad.** Swipe up and down with two fingers in the Notes panel, then in the arrangement, letting your fingers drift a little sideways. *It scrolls straight.* Then swipe sideways: *it goes along the song.* (Fixed after playtest 5; tested by numbers only, never on a trackpad.)
