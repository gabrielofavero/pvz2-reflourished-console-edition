![Splash Screen](assets/splashscreen.png)

# PvZ2: Reflourished Console Edition

Hi there! I've wanted to do this project for a long time. This is a console-optimized port of **Plants vs. Zombies 2: Reflourished**. The idea here is basically to deliver the exact same content from Reflourished v1.5.0, but in a way where you can fully navigate any menu and play in a very similar way to the Replanted / Legacy 360 & PS3 versions! For those who don't know, Reflourished is an excellent PvZ2 mod that has all the base game content without microtransactions and also adds new plants and levels.

https://github.com/user-attachments/assets/f308c65b-8745-4fb5-977e-fa12ae5ed62c

The target platforms are Xbox UWP (Series X/S and One/One X) and Windows (UWP and portable build). Other platforms would take a huge amount of work and right now I just want to focus on getting a stable experience. However, the project's proprietary code is MIT-licensed, so feel free to adapt it away :)

https://github.com/user-attachments/assets/52b47466-aa66-497d-9439-4b82a5c7d413

And in case you are wondering how this is being done, it's an adaptation of [Reflourished-Darwin](https://github.com/oenderg/Reflourished-Darwin), a native port of the game, plus [ScarletNX](https://github.com/scarletnx/ScarletNX) for translating Android ARM64 libraries to x64. This is basically a console port of a recompilation of a mod of a free-to-play mobile game, so not the best scenario to work with, but I'll do my best to deliver something worth playing.

## What you can expect (Once it's done!)

- The full **Plants vs. Zombies 2: Reflourished** game
- Controller-optimized interfaces so that you can navigate each page with a controller. Some interactions will feel more natural than others, because at the end of the day it's still a mobile game design and I can't simply make drastic design choices to the detriment of the original game design
- Controller-friendly gameplay very much inspired by how **Replanted** and the Legacy console ports worked
- Very minor new settings and interface layouts. Just the bare minimum to improve accessibility.

## What is NOT in the port

- **Multilingual support:** I really wanted to have the same supported languages as the base PvZ2, but the Reflourished mod itself only supports EN-US. And it's not as easy as picking the translations from the base game, as from what I could gather there are more than 20,000 new dialogues just for this mod! As a non-native speaker, believe me when I say I'm sorry for that, but it's basically a project on its own and I just cannot commit to it. And yes, I considered porting the base PvZ2 instead just due to this, but Reflourished is, at the end of the day, the best offline experience.
- **Co-op, versus and modes from Replanted:** Kind of a missed opportunity since it's a core feature of Replanted, but that would mean basically doing new segments of a recompiled mod of a game. It would expand the project scope to a level that wouldn't be healthy for a single dev to take on.
- **4K rendering or upscaled textures:** The game's original textures are closer to 2K, and rendering at 4K would add little to no detail to them. I'd rather leave this as is than do some weird AI upscale that might or might not please people.

## How to Install

Once the game is released, 3 builds will be available: Xbox UWP, Windows UWP and Windows Portable .zip. For Xbox, you simply open Dev Mode, open the Developer Portal in your browser and install the file. Windows UWP is even simpler: click on the file, install and play. Zip is as you would expect: extract and the .exe is right there.

And yes, you can build the game yourself with the dev.ps1 script in the project root, buuut I'm not going to give much info on that as it's not the intended way to play and you'll probably be greeted with an (even) more unstable version of the game.

## Current status (Dec 18, 2026)

I'm focusing on the Xbox build first. We are at a point where the game boots, the main menu and world select are fully navigable and some levels are playable from start to finish, so it's getting there!

Buut we have some unimplemented features and screens, which cause crashes. And there are some interactions I still need to figure out a better way to handle with the controller (using and buying plant food, buying plants from the plant selector, etc.). For menu items and interfaces overall, most are mapped but not everything. And the game runs well most of the time, but some very specific pages (almanac, changelog notes from the Reflourished devs) give us massive frame dips.

In other words: not ready yet and a long way to go.

Once everything looks good to me and I'm not able to find bugs by myself anymore, I'll do a **pre**-release. Note the word **pre**. It will basically be a build focused on people with different Xbox models (I'm testing only on Series X) and different PC specs to see how things are going, + for people to help me discover unimplemented functions + screens.

No ETA on a stable release.

## Asset notes and AI usage

As you might have noticed, at no time did I mention that you need to provide your own assets etc etc. That's because we have everything here. All of the parent projects, Darwin and the original Reflourished APK, include everything, so we are keeping the same strategy. Under the [EA policy for PvZ modding](https://help.ea.com/en/articles/plants-vs-zombies/mod-policy/), our project fits what is considered acceptable, but if for some reason we lose the ability to have assets here, I'll work on an importer version instead.

And yes, this is an AI-assisted project, as most of these ports / recomps are. Doing my best to not be a slop port tho.