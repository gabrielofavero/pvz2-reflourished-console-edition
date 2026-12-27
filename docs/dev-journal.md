# Dev Journal

Some notes that I'm writing about the project!

## Dec 27, 2026

Happy (late) holidays to anyone reading this! (Which is probably no one). Things are getting more stable. I did some audits to catch ARM64-to-x64 translation issues that were crashing the game, and that helped a lot. I've also implemented JIT (just-in-time) processing in the game, meaning that if we don't have a translation, the game will try to do it in real time. Very experimental, but it might give good results. We'll see.

I figured the best course of action is for me to play the entire game from scratch and, on each level, if I see a bug, a crash, or an unoptimized interface, I'll stop and fix it. This will make things extra slow in terms of delivery, but it's honestly the best way for me to safeguard quality. I've said that a few times, but it's better to release a (somewhat) stable version way in the future than to rush out some slop, even if at first it will be a beta-tester only release.

Right now, I'm in Ancient Egypt. The tutorial levels are fully adapted, and I just finished adapting the camel-matching minigame.

## Dec 20, 2026

Good progress. I'm seeing fewer crashes related to unimplemented features than before, but for now I haven't tested all worlds, and have only tested a few levels, so there are probably a lot of files with missing translations that will cause crashes until I figure them all out.

Today I made many changes to the tutorial flow, replacing touch instructions with controller instructions and adapting new screens.

I've also planned the feature for co-op, but haven't begun implementing it yet. Stable game first, co-op later.

## Dec 18, 2026

I'm focusing on the Xbox build first. We are at a point where the game boots, the main menu and world select are fully navigable and some levels are playable from start to finish, so it's getting there!

But we have some unimplemented features and screens that cause crashes. And there are some interactions I still need to figure out a better way to handle with the controller (using and buying plant food, buying plants from the plant selector, etc.). For menu items and interfaces overall, most are mapped but not everything. And the game runs well most of the time, but some very specific pages (almanac, changelog notes from the Reflourished devs) give us massive frame dips.

In other words: not ready yet and a long way to go.

Once everything looks good to me and I'm not able to find bugs by myself anymore, I'll do a **pre**-release. Note the word **pre**. It will basically be a build focused on people with different Xbox models (I'm testing only on Series X) and PC specs to see how things are going, and to help me discover unimplemented functions and screens.
