![Splash Screen](assets/splashscreen.png)

# PvZ2: Reflourished Console Edition

Hi there! I've wanted to do this project for a long time. This is a console-optimized port of **Plants vs. Zombies 2: Reflourished**. The idea here is basically to deliver the exact same content from Reflourished v1.5.0, but in a way where you can fully navigate any menu and play in a very similar way to the Replanted / Legacy 360 & PS3 versions! For those who don't know, Reflourished is an excellent PvZ2 mod that has all the base game content without microtransactions and also adds new plants and levels.

https://github.com/user-attachments/assets/f308c65b-8745-4fb5-977e-fa12ae5ed62c

The target platforms are Xbox UWP (Series X/S and One/One X) and Windows (UWP and portable build). Other platforms would take a huge amount of work and right now I just want to focus on getting a stable experience. The project's original code is licensed under [GPL-2.0-only](LICENSE). Copyright (c) 2026 Gabriel Favero.

https://github.com/user-attachments/assets/52b47466-aa66-497d-9439-4b82a5c7d413

And in case you are wondering how this is being done, it's an adaptation of [Reflourished-Darwin](https://github.com/oenderg/Reflourished-Darwin), a native port of the game, plus [ScarletNX](https://github.com/scarletnx/ScarletNX) for translating Android ARM64 libraries to x64. This is basically a console port of a recompilation of a mod of a free-to-play mobile game, so not the best scenario to work with, but I'll do my best to deliver something worth playing.

## What you can expect (Once it's done!)

- The full **Plants vs. Zombies 2: Reflourished** game
- **Controller-optimized interfaces** so that you can navigate each page with a controller. Some interactions will feel more natural than others, because at the end of the day it's still a mobile game design and I can't simply make drastic design choices to the detriment of the original game design
- **Controller-friendly gameplay** very much inspired by how Replanted and the Legacy console ports work
- **Keyboard, controller, and mouse input** in the Xbox and Windows UWP builds. Prompts follow the last keyboard or controller input. Use arrow keys to move focus, Enter to activate the focused control, and Esc to go back or pause. A physical mouse also works with either prompt style.
- **Local two-player co-op** is in development for Xbox and Windows UWP. Press <img src="assets/buttons/26%20Menu.png" alt="Menu" width="20"> on the second controller in the plant chooser or on the lawn. Alternate plant picks, then play with separate cursors and a shared seed bank, sun balance, and Plant Food stock. Player two can leave through **Drop Out** in their pause menu. [Implementation and verification status](docs/plans/in-progress/2026-12-20-two-player-co-op.md)

## What is NOT in the port

- **Multilingual support:** I really wanted to have the same supported languages as the base PvZ2, but the Reflourished mod itself only supports EN-US. And it's not as easy as picking the translations from the base game, as from what I could gather there are more than 20,000 new dialogues just for this mod! As a non-native speaker, believe me when I say I'm sorry for that, but it's basically a project on its own and I just cannot commit to it. And yes, I considered porting the base PvZ2 instead just due to this, but Reflourished is, at the end of the day, the best offline experience.
- **New gameplay modes:** Reflourished already expands the game quite a lot, so I won't be making anything extra in terms of content (sorry, no versus).
- **4K rendering or upscaled textures:** The game's original textures are closer to 2K, and rendering at 4K would add little to no detail to them. I'd rather leave this as is than do some weird AI upscale that might or might not please people.

## Keyboard shortcuts

On the lawn, **1–4**, **Q/W/E/R**, **5**, and **T** select visible seed packets in order. **S** selects the shovel, **F** selects Plant Food, **Tab** toggles Fast Forward, **Z/X/C** select power-ups, and **Space** collects available drops. Yellow labels identify the visible shortcut controls. On Xbox, press both sticks to toggle the controller mouse when a physical mouse is disconnected.

## How to Install

Once the game is released, three builds will be available: Xbox UWP, Windows UWP and Windows Portable .zip. For Xbox, you simply open Dev Mode, open the Developer Portal in your browser and install the file. Windows is even simpler: if UWP, just run it. If zip, extract it first.

To build on a new Windows PC, follow the [build guide](docs/building.md). `setup.ps1` restores the pinned dependencies and game inputs from public downloads; `build.ps1` builds the Windows and Xbox UWP packages and can install them. Development builds are still unstable.

## Current status

You can find the latest updates on the [Dev Journal](./docs/dev-journal.md), but to sum things up, the game is in a semi-playable stage. Some levels work great, others need adjustments. The goal is to fix as many things as I can before thinking about a closed beta.

No ETA on a stable release.

## Asset notes and AI usage

As you might have noticed, at no time did I mention that you need to provide your own assets etc etc. That's because we have everything here. All of the parent projects, Darwin and the original Reflourished APK, include everything, so we are keeping the same strategy. Under the [EA policy for PvZ modding](https://help.ea.com/en/articles/plants-vs-zombies/mod-policy/), our project fits what is considered acceptable, but if for some reason we lose the ability to have assets here, I'll work on an importer version instead.

And yes, this is an AI-assisted project, as most of these ports/recompilations are. Doing my best not to make this a slop port, though.
