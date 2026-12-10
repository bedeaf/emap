# emap

Draws a file's byte entropy as a grayscale image.

Each pixel stands for one slice of the file. Its gray level is the Shannon
entropy of the bytes around that slice, which is a measure of how hard the next
byte is to guess:

- **black**: every byte is the same, such as zero padding
- **gray**: structured data, such as machine code, tables and text
- **near white**: bytes that look random, such as compressed or encrypted data or hash tables

By default the pixels follow a generalized Hilbert curve, which fills a
rectangle of any size. Bytes that sit close together in the file stay close
together in the image, so sections show up as blobs. `-l` lays the pixels out
in plain rows instead.

![libc.so.6 along a Hilbert curve (left) and in rows (right)](example.png)

## Build

```sh
make
make PREFIX=~/.local install    # installs emap and emap-wall
```

You need a C++20 compiler. `emap-wall` also needs ImageMagick 7 (`magick`).

## Usage

```sh
emap [-s SIZE] [-w WINDOW] [-l] FILE > out.pgm
magick out.pgm out.png
```

| option | meaning | default |
|---|---|---|
| `-s SIZE` | `WIDTHxHEIGHT`, or one number for a square; each side 1 to 8192 | 256 |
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

Lays a dark entropy map over a whole wallpaper:

```sh
emap-wall [-e] [-z ZOOM] [-m MAX] [-w WINDOW] [-f FROM,TO] FILE BASE OUT

# the map alone, on black
magick -size 1920x1080 xc:black black.png
emap-wall -e -w 64 -m 56 /usr/local/bin/dwm black.png wall.png

# the map behind a picture, fading out toward the right
emap-wall -w 64 -f 40,70 /usr/local/bin/dwm picture.png wall.png

feh --bg-fill wall.png
```

| option | meaning | default |
|---|---|---|
| `-e` | spread the grays evenly (histogram equalisation) before darkening: more texture, but a gray no longer stands for a fixed entropy | off |
| `-z ZOOM` | size of one map pixel on screen; the map is the wallpaper's size divided by ZOOM | 2 |
| `-m MAX` | brightest gray of the map, 0 to 255 | 48 |
| `-w WINDOW` | bytes per entropy window, passed to emap | 256 |
| `-f FROM,TO` | fade the map out between FROM% and TO% of the width; `70,40` fades toward the left | no fade |

emap-wall blends the map in with "lighten", so it shows only where the
wallpaper is darker than the map. For a small file such as a 100 KB binary, a
smaller window (`-w 64`) keeps more detail.

## Credits

The curve is a C++ port of [gilbert](https://github.com/jakubcerveny/gilbert)
by Jakub Červený, under the 2-clause BSD license. The full notice is in
`emap.cpp`.
