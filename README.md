# emap

Draws a file's byte entropy as a grayscale image.

Each pixel stands for one slice of the file. Its gray level is the Shannon
entropy of the bytes around that slice, which is a measure of how hard the next
byte is to guess:

- **black**: every byte is the same, such as zero padding
- **gray**: structured data, such as machine code, tables and text
- **near white**: bytes that look random, such as compressed or encrypted data or hash tables

By default the pixels follow a Hilbert curve. Bytes that sit close together in
the file stay close together in the image, so sections show up as blobs. `-l`
lays the pixels out in plain rows instead.

![libc.so.6 along a Hilbert curve (left) and in rows (right)](example.png)

## Build

```sh
make
make PREFIX=~/.local install    # installs emap and emap-wall
```

You need a C++20 compiler. `emap-wall` also needs ImageMagick 7 (`magick`).

## Usage

```sh
emap [-s SIDE] [-w WINDOW] [-l] FILE > out.pgm
magick out.pgm out.png
```

| option | meaning | default |
|---|---|---|
| `-s SIDE` | image is SIDE x SIDE pixels, a power of two up to 8192 | 256 |
| `-w WINDOW` | bytes measured around each pixel, 2 to 65536 | 256 |
| `-l` | rows instead of a Hilbert curve | off |

The output is a binary PGM (P5) image. emap refuses to write it to a terminal.

## How a pixel is computed

1. Pixel `i` of `N` stands for the offset `(i + 0.5) * size / N`.
2. emap counts each byte value in a window of `w` bytes around that offset.
   Near the start and end of the file the window slides inward, so every pixel
   counts exactly `w` bytes.
3. The entropy is `H = log2(w) - Σ c·log2(c) / w`, where `c` runs over the 256 counts.
4. The gray level is `255 · H / log2(min(w, 256))`.

A 256-byte window can't show random data as pure white. 256 random bytes repeat
some values and miss others, so they score about 7.2 bits instead of 8, which
comes out as gray 225–232. A larger window (`-w 4096`) gets closer to 8, but it
blurs small regions.

## emap-wall

Puts a dark entropy map onto a wallpaper:

```sh
emap-wall [-s SIDE] [-z ZOOM] [-m MAX] [-x X] [-y Y] FILE BASE OUT
emap-wall /usr/local/bin/dwm wall.png wall-emap.png && feh --bg-fill wall-emap.png
```

The map is zoomed with nearest-neighbour scaling, so its pixels stay sharp. Its
brightest gray is `MAX`, 48 by default. emap-wall blends it in with "lighten",
so it shows only where the wallpaper is darker than the map. By default the map
is centred vertically, and its left margin matches its top margin.
