<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/wallyos-banner-dark.png">
  <img src="docs/wallyos-banner-light.png" alt="WallyOS — A little robot. A lot of personality.">
</picture>

A little robot. A lot of personality. Custom firmware for Anki / Digital Dream Labs **Vector** that turns him into a playful little companion: his own behaviours, moods, games, screen effects and sounds, while keeping full voice control.

[**Set up a robot**](https://bornaradusin.github.io/WallyOS/setup/) · [**Getting started**](https://github.com/bornaradusin/WallyOS/wiki#requirements) · [**Build & install**](https://github.com/bornaradusin/WallyOS/wiki#install) · [**Wiki**](https://github.com/bornaradusin/WallyOS/wiki) · [**Releases**](https://github.com/bornaradusin/WallyOS/releases)

<p align="right">
  <a href="https://www.buymeacoffee.com/bornaradusin">
    <img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me a Coffee" width="140">
  </a><br>
  <sub>☕ All support goes to the Claude subscription and other costs that keep these projects going. Every coffee helps keep the updates coming. Thank you!</sub>
</p>

## Meet Wally

WallyOS is a complete firmware of its own: its own Linux system, its own personality, sounds and look, its own
setup page, update system and Home Assistant integration. Everything below is what WallyOS adds.

**Personality**
- **Dozens of new behaviours** with their own animations and sounds: peekaboo, getting shy, sweet compliments, asking to be picked up, sniffing around, daydreaming, patrolling, finding treasure, humming while he drives, sneezing, hiccups, stretches, snake on his face and more.
- **Moods:** a happy wiggle after petting, grumbles when frustrated, lonely after a while alone, proud after docking. Ignore him for long or handle him roughly and he gets a bit grumpy; play with him and he cheers up.
- **Games and tricks:** comes to your hand, laser chase, high five, fist bump, rock paper scissors, dice, coin, magic 8-ball, staring contest, play dead, beatbox, reminders and more.
- **15 new tricks and games:** peekaboo, ticklish, hide and seek, come here, cheer, too hot, birthday, freeze, bless you, boo, kiss, fire truck, animal impressions, workout and snack.
- **More variety:** his idle tricks rarely repeat, and he remembers what he did even after a restart.
- **Calmer at night:** snores only as he falls asleep, then sleeps quietly; smarter about when to listen for music.
- **Bedtime and wake-up time:** set them in wire-pod; he sleeps through until morning, and “Hey Wally” or a touch still wakes him.

**Look and sound**
- Amber-gold eyes, a solar-charge boot screen and the “Hey Wally” wake word.
- **Speech glow:** his back lights pulse with his words.
- **Voice tricks:** a Wild West whistle with a cowboy dance, a Formula One rev with a racing screen, and devil eyes for "how bad are you".
- **Back-light packs**, screen brightness with auto-dim, and optional smoother 60 fps animations.
- **Levelled sounds:** his own sounds play at the same volume as Vector's.
- **Style switches (test feature):** turn the Viccyware or WallyOS animations and sounds off in wire-pod; Vector's own always stay on.
- **Scan lines and face overlays:** set the scan lines from off to normal, and show a picture inside his eyes: pride flags, a frog, a rainbow, a galaxy or your own.

**Smarter and faster**
- **Smarter driving:** better route planning and obstacle checks, gentle unsticking, and keeps clear of his charger.
- **Better listening:** hears you better, also while driving; say the wake word or press his button while he answers to speak again.
- **Voice commands come first:** reactions don't interrupt what you asked for.
- **Habitat mode:** white lines on a desk or floor are his edge, so he can play freely without walls.
- **Starts in about half the time**, sees better in the dark, and saves no voice recordings.
- **Runs cooler:** less work while he's idle, lighter face checks when nobody is around, and a quieter link to Home Assistant.

**WallyOS Linux, its own system**
- Compressed memory for more headroom, a leaner system without developer tools, smaller logs in memory, unique SSH keys for every robot and automatic clean-up of old crash reports. His firmware name shows WallyOS.

**Connected**
- **Home Assistant integration:** messages, announcements, sensors, settings, back-button actions, back lights and WallyOS updates.
- **[My wire-pod build](https://github.com/bornaradusin/wire-pod):** local Whisper, WallyOS settings pages, restart and power off buttons, and one-click WallyOS setup.
- **Automatic updates** from this repository's releases, or one click on **Update** in wire-pod to get a new version the moment it's out.

Works on **any Vector**: the [setup page](https://bornaradusin.github.io/WallyOS/setup/) unlocks him if needed and installs WallyOS. You also need a voice server such as wire-pod. See the [wiki](https://github.com/bornaradusin/WallyOS/wiki) for the full feature list, requirements and installation instructions.

## Community

Join the [Discussions](https://github.com/bornaradusin/WallyOS/discussions): suggest and vote on [ideas](https://github.com/bornaradusin/WallyOS/discussions/categories/ideas), ask [questions](https://github.com/bornaradusin/WallyOS/discussions/categories/q-a) and [show off your robot](https://github.com/bornaradusin/WallyOS/discussions/categories/show-and-tell). New releases are announced there too. Something broken? [Report a bug](https://github.com/bornaradusin/WallyOS/issues/new/choose).

## Robot count

[![WallyOS robot count](https://wallyos-count.pc5-results.workers.dev/v1/card.svg)](https://bornaradusin.github.io/WallyOS/count/)

Three times a day a WallyOS robot sends its WallyOS version, its country (from its internet connection; the address isn't stored) and an anonymous code that changes every day, so we can [count the robots](https://bornaradusin.github.io/WallyOS/count/). No name, serial number or IP address is stored.

## Credits & license

**Author:** [bornaradusin](https://github.com/bornaradusin)

Based on Anki's Vector source code. Includes work from [WireOS](https://github.com/os-vector/wire-os-victor), [Viccyware](https://github.com/The-Viccyware-Group/Viccyware), [1.6-claude](https://gitlab.com/gdh/victor-1.6-claude) and the Vector community. [Full credits](https://github.com/bornaradusin/WallyOS/wiki#credits) · [License](LICENSE) · [License notes](LICENSE-README)

An independent hobby project, not affiliated with Anki, Digital Dream Labs, WireOS or the Viccyware Group.
