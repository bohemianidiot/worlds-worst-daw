# Help: the in-app guide

Status: built (first version). **DRAFT** wording and look; Stephen marks it up.

## Purpose
Someone new to DAWs (the friend, who now has a build on his Mac) opens the app and doesn't know what the panels are or what order to do things in. The guide explains each window and walks through making a first song, beside the work (Stephen, 2026-12-22).

## Pillars served
1 (a panel like any other, themed), 9 (it shows the current names and shortcuts). The pitch's "someone who never opens any of it still has fun".

## Prior art (searched 2026-12-22)
- **Ableton Live:** a Help View docked beside the set with step-by-step lessons, so you read and do at once ([Engadget on Ableton's lessons](https://www.engadget.com/2017/05/08/ableton-interactive-lessons/) covers its web lessons; the in-app view is from product knowledge). **Borrow:** a docked panel next to the work, short numbered lessons.
- **FL Studio's hint bar, Logic's Quick Help:** explain what's under the mouse. Not borrowed here (our tooltips do part of it).
- **GarageBand:** reviewers praise its guided start over a blank screen ([MusicRadar](https://musicradar.com/news/best-beginner-daws)). Searches found little user opinion on in-app tutorials beyond wishing for them ([Capterra, Live reviews](https://www.capterra.com/p/186429/Live/reviews/?page=5)).

## Behaviour
- **Help ▸ Guide** (action `help.guide`, beside Options; no key) shows or hides the **Guide** panel. The first time it docks along the right edge; after that it reopens where it was. It docks, floats, pops out and resizes like any panel.
- **It follows you:** open or closed is one app-wide choice, the same in every workspace tab. Where it sits (docked, floating) is each tab's, and is remembered.
- **Content:** two groups, *Around the app* (a section per panel) and *Make your first song* (numbered steps using each part). Click a title to fold or open; several can be open. Which are open is remembered. The first time, only *Start here* is.
- **Names and shortcuts** are filled in from the actions list, so they match this OS and any rebinding (from the next time the panel is shown or resized).
- Plain text: no pictures, no highlighting of buttons, no progress tracking.

## The text
`resources/help/guide.md`, embedded in the app: `# group`, `## title {panel ids}`, then one paragraph, `- ` bullet or `1. ` step per line. `{action.id}` becomes the action's name and shortcut, `{ctrl}` and `{alt}` this OS's names.

**Keeping it current:** any roadmap step that changes what a user sees or does updates the guide in the same commit (CLAUDE.md workflow; the reviewer checks).

## Connections
Named actions: `help.guide`, under a Help menu. Styles: element `browser/guide` (the section cards); titles are the zone's buttons. Saving: open sections and shown or hidden in app settings; place in the workspace layout. Parts inside a panel, undo, automation, routing: nothing to add.

## Not covered
Highlighting the control a step means, pictures, search within the guide, opening the section for the focused panel, typed-over text in other languages.

## Tests
`GuideTest`: parsing, token filling, every token names an action, every panel registered in Main.cpp has a section. Playtest: read a walkthrough section and do it.
