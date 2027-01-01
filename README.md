<img src="icon.png" alt="Listening Stats logo" width="120">

# Listening Stats

![All 14 screens of Listening Stats, with made-up plays](pictures/preview.png)

An app for music players with Y2Linux and Reborn: listening time, top songs, artists, albums and genres, when you listen, streaks and
what you haven't played yet, for 7 days, 30 days, 12 months or all time.
Songs and albums show the cover inside the song file (FLAC and MP3).

**Themes:** choose one in the app under **Settings > Theme**. Select goes to the next one.

![The Ransom Note theme, with made-up plays](pictures/ransom-note.png)

It reads the play log Reborn writes once you switch on **Settings > Music & Storage > Last.fm > Also Write .scrobbler.log**
(no account needed), and for genres the tags of your FLAC and MP3 files. Songs in other formats count, but have no genre here.
Nothing leaves the player.

**Buttons:** the wheel moves, Select opens, Back goes back, Previous and Next change the period.

## Install

You need Y2Linux Beta 9.3.80 or later.

1. Download `listening-stats-4.zip` from the [latest release](https://github.com/CrypticNuts/listening-stats/releases/latest) and unzip it.
2. Connect the player to your computer and copy the **Apps** folder to Internal Storage, or to the SD card. If there is one already,
   copy the `listening-stats` folder into it, so that you have `Apps/listening-stats/manifest.json`.
3. On the player, switch on **Settings > Music & Storage > Last.fm > Also Write .scrobbler.log**. Only plays from then on count.
4. Hold **Back** on Home, choose **Listening Stats**, then **Install**.

Music stops while an app is open. To leave the app, hold **Back** for about a second.

**Update:** copy the new `listening-stats` folder over the old one, hold **Back** on Home, hold **Select** on Listening Stats and choose **Update**.

After you change the tags of your songs, choose **Settings > Read All Songs Again** in the app.

## Build

With the [Y2Linux SDK](https://github.com/SchulzCode/Y2Linux/blob/main/docs/developer/APP-GUIDE.md): `y2app sim .` to try it in a window, `y2app pack .` for the player.

## Test

`tests/sample_log.py` makes up a log from your music. `tests/count.c.txt` and `tests/count_again.py` count the same log in two ways;
their output has to be the same. `tests/damaged.c.txt` reads songs with every kind of damage.

## Thanks

The Ransom Note theme is inspired by the Redline theme of [Mothtune-P5](https://github.com/LKaaby/mothtune-P5/tree/redline-theme). Its
drawing code is this app's own. Its letters are [Anton](https://github.com/googlefonts/AntonFont), under the
[SIL Open Font License](assets/Anton-OFL.txt).
