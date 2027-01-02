## To Me, My Music.

Your basic, Youtube to MP3 converter, with some added features for bulk property editing and music discovery. 
Aimed at providing quick downloads and bulk playlist support- (can download a 7m song in less time than a 15s ad)
Warning use of this app may violate Youtube's terms of service- so make sure you have permission to download whatever gets downloaded.

![alt text](sample.png)
(This is an example of a hypothetical use of the app - downloading the soundtrack to Expedition 33 is not endorsed- even though it is a bopping soundtrack ;) )

## Features

### Converter
* Convert: Converts the inputed url to an mp3 file and downloads it
* Find Similar: Use Youtube Mixes behind the scenes to download and create a playlist of similar songs to the inputed url. 
* Numerical Input Dropdown: Increase how many songs are discovered in 'Find Similar'
* Discover artists (Toggle): Skips 'Find Similar' discoveries that feature a repeated artist (the specified discovery count will still be reached)
* Block ads: Blocks adverts from youtube (toggle on/ off as needed- it can be faster to leave this off for videos with fewer adverts as youtube can limit opening speeds if it suspects an ad block). When 'block ads' is disabled and a skip option appears- users can manually take action to press skip to quicken the download. 

### My Music
* Folder (Icon): Open up downloaded by browsing folders (music downloaded is automatically added here)
* Edit (Icon): Edit the file name, song name, year, genre, album, track number, and artist of all songs that have been ticked in the view. Repeated wording i.e 'Battle Theme: {song_name}' can be bulk edited so only the repeated portion is removed/ modified. 
* Remove (Icon): Removes the song from the loaded music (this not delete the downloaded music)

* Repeat (Icon):
    * Disabled: Songs & albums/ folders do not repeat when all songs in that folder have been played
    * All (World): Loops throughout all opened folders and songs
    * Folder/ Album: Loops throughout the folder/ Album of the contained song
    * Song: Repeats the current song
* Shuffle (Icon): Disabled -> play order of songs is linear or Enabled -> play order of songs is random/ shuffled


## Prerequisites

```powershell
winget install Git.Git
winget install Kitware.CMake
winget install Microsoft.VisualStudio.Community --override "--passive --wait --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
winget install Microsoft.EdgeWebView2Runtime
```

## Build

```powershell
git clone https://github.com/alasdair-pb/to-me-my-music.git
cd to-me-my-music
cmake --preset core
cmake --build --preset core
```

## Run

```powershell
& "build/core/app/Debug/To Me, My Music.exe"
```
