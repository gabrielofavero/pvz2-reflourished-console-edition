# PvZ2: Reflourished on Xbox

Hi there! I've wanted to do this project for a long time. This is a console-optimized port of *Plants vs. Zombies 2: Reflourished* for eighth- and ninth-generation Xbox consoles in Developer Mode. The goal is to make this mobile game fully playable with a controller: interfaces and gameplay!

For those who don't know, Reflourished is an excellent PvZ2 mod that has all the base game content without microtransactions and also adds new plants and levels. The port builds on [Reflourished-Darwin](https://github.com/oenderg/Reflourished-Darwin) and uses [ScarletNX](https://github.com/scarletnx/ScarletNX) to translate the Android ARM64 libraries to x64 before packaging the Xbox app.

The port targets Reflourished 1.5.0, with support for future releases planned. And yes, this is Xbox-only. However, the project's code is MIT-licensed, so feel free to adapt it away :)

## What's in the port
- The full *Plants vs. Zombies 2: Reflourished* experience in US English, at up to 2K resolution.
- Controller-optimized gameplay inspired by the original *Plants vs. Zombies* on Xbox 360 and PS3 and by *Replanted*.
- An interface optimized for controllers.
- Mouse support as a fallback. I added it to navigate screens before their controller controls were ready and kept it just in case.

## What is NOT in the port
- *Multilingual support:* Reflourished is only in English, and adding other languages would be a project of its own. The mod has more than 20,000 unique lines of code.
- *Interfaces totally reimagined.* At the end of the day, this is a mobile game that was never ported over. My goal is to make every screen usable with a controller, not to do a a crazy PvZ2 Console Electric Boogaloo.
- *Co-op and new modes:* Again, the goal is only to bring the existing game to Xbox. This would practically make it impossible for us to upgrade the game to new versions in the future without massive refactoring.
- *4K rendering or upscaled textures:* The game's textures are closer to 2K, and rendering at 4K would add little detail to them, even on Series X. I'd rather keep the original artwork because AI upscaling can alter the artists' intent. Honestly, the existing assets still look good.

## How to Install

Once the game is released, download the latest Xbox package from the Releases section and install it through Xbox Device Portal in Developer Mode. The package includes the game data, so you can launch the game after installing it.

## Asset notes and AI usage

This project adapts a free mod of a free-to-play game. Under the [EA policy for PvZ modding](https://help.ea.com/en/articles/plants-vs-zombies/mod-policy/), the repository includes textures used by the port, and the Xbox package includes the game data.

And yes, this is an AI-assisted project. However, I designed all of the UI interactions myself.

