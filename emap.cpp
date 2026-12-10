// emap: draw a file's byte entropy as a grayscale PGM image.
//
// Each pixel stands for one slice of the file. Its gray level is the Shannon
// entropy of the bytes around that slice: black means every byte is the same,
// white means the bytes look random (compressed or encrypted data). Pixels
// follow a generalized Hilbert curve by default, so bytes that sit close
// together in the file stay close together in the picture and sections show
// up as blobs instead of thin stripes. The image can be any width x height.

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

using namespace std;

[[noreturn]] static void usage() {
    cerr << "usage: emap [-s SIZE] [-w WINDOW] [-l] FILE > out.pgm\n"
            "  -s SIZE    WIDTHxHEIGHT, or one number for a square; each side 1..8192 (default 256)\n"
            "  -w WINDOW  bytes measured around each pixel, 2..65536 (default 256)\n"
            "  -l         lay pixels out in rows instead of along the curve\n";
    exit(2);
}

// "480x270" or "256" -> width, height. False if malformed or out of range.
static bool parse_size(const string &s, long &width, long &height) {
    size_t x = s.find('x');
    try {
        size_t used = 0;
        width = stol(s.substr(0, x), &used);
        if (used != (x == string::npos ? s.size() : x))
            return false;
        height = width;
        if (x != string::npos) {
            height = stol(s.substr(x + 1), &used);
            if (used != s.size() - x - 1)
                return false;
        }
    } catch (const exception &) {
        return false;
    }
    return width >= 1 && width <= 8192 && height >= 1 && height <= 8192;
}

// Generalized Hilbert ("gilbert") curve for a rectangle of any size, ported
// from gilbert2d.py in https://github.com/jakubcerveny/gilbert
//
// Copyright (c) 2018, Jakub Červený
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// * Redistributions of source code must retain the above copyright notice, this
//   list of conditions and the following disclaimer.
//
// * Redistributions in binary form must reproduce the above copyright notice,
//   this list of conditions and the following disclaimer in the documentation
//   and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
// FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
// DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

static long sgn(long v) { return (v > 0) - (v < 0); }

// Python's v // 2 (rounds toward minus infinity; C++ rounds toward zero).
static long half(long v) { return v >= 0 ? v / 2 : -((1 - v) / 2); }

// Appends the cells of the rectangle spanned by (ax, ay) and (bx, by) from
// (x, y), in curve order.
static void gilbert(long x, long y, long ax, long ay, long bx, long by,
                    vector<pair<long, long>> &out) {
    const long w = labs(ax + ay), h = labs(bx + by);
    const long dax = sgn(ax), day = sgn(ay);  // unit major direction
    const long dbx = sgn(bx), dby = sgn(by);  // unit orthogonal direction

    if (h == 1) {  // trivial row fill
        for (long i = 0; i < w; i++, x += dax, y += day)
            out.emplace_back(x, y);
        return;
    }
    if (w == 1) {  // trivial column fill
        for (long i = 0; i < h; i++, x += dbx, y += dby)
            out.emplace_back(x, y);
        return;
    }

    long ax2 = half(ax), ay2 = half(ay), bx2 = half(bx), by2 = half(by);
    const long w2 = labs(ax2 + ay2), h2 = labs(bx2 + by2);

    if (2 * w > 3 * h) {
        if (w2 % 2 != 0 && w > 2) {  // prefer even steps
            ax2 += dax;
            ay2 += day;
        }
        // long case: split in two parts only
        gilbert(x, y, ax2, ay2, bx, by, out);
        gilbert(x + ax2, y + ay2, ax - ax2, ay - ay2, bx, by, out);
    } else {
        if (h2 % 2 != 0 && h > 2) {  // prefer even steps
            bx2 += dbx;
            by2 += dby;
        }
        // standard case: one step up, one long horizontal, one step down
        gilbert(x, y, bx2, by2, ax2, ay2, out);
        gilbert(x + bx2, y + by2, ax, ay, bx - bx2, by - by2, out);
        gilbert(x + (ax - dax) + (bx2 - dbx), y + (ay - day) + (by2 - dby),
                -bx2, -by2, -(ax - ax2), -(ay - ay2), out);
    }
}

int main(int argc, char **argv) {
    long width = 256, height = 256, window = 256;
    bool linear = false;
    for (int opt = 0; (opt = getopt(argc, argv, "s:w:l")) != -1;) {
        switch (opt) {
        case 's':
            if (!parse_size(optarg, width, height)) {
                cerr << "emap: SIZE must be WIDTHxHEIGHT or one number, each 1..8192\n";
                return 2;
            }
            break;
        case 'w': window = atol(optarg); break;
        case 'l': linear = true; break;
        default: usage();
        }
    }
    if (optind != argc - 1)
        usage();
    if (window < 2 || window > 65536) {
        cerr << "emap: WINDOW must be between 2 and 65536\n";
        return 2;
    }
    if (isatty(STDOUT_FILENO)) {
        cerr << "emap: the output is a binary PGM image; redirect it to a file\n";
        return 2;
    }

    const char *path = argv[optind];
    ifstream in(path, ios::binary);
    if (!in) {
        cerr << "emap: " << path << ": " << strerror(errno) << '\n';
        return 1;
    }
    vector<unsigned char> data{istreambuf_iterator<char>(in), istreambuf_iterator<char>()};
    if (data.empty()) {
        cerr << "emap: " << path << ": empty or unreadable file\n";
        return 1;
    }

    const long n = static_cast<long>(data.size());
    const long w = min(window, n);  // every pixel measures exactly w bytes

    // H = log2(w) - sum(c * log2(c)) / w, with c the count of each byte value.
    // c * log2(c) is looked up instead of computed for every pixel.
    vector<double> clog(w + 1, 0.0);
    for (long c = 1; c <= w; c++) {
        const auto dc = static_cast<double>(c);
        clog[c] = dc * log2(dc);
    }
    // The highest entropy w bytes can have: every value equally often.
    const double hmax = log2(static_cast<double>(min(w, 256L)));
    const auto dw = static_cast<double>(w);

    const long pixels = width * height;
    const double step = static_cast<double>(n) / static_cast<double>(pixels);

    // Where pixel i goes: along the curve, or row by row.
    vector<pair<long, long>> order;
    order.reserve(pixels);
    if (linear)
        for (long i = 0; i < pixels; i++)
            order.emplace_back(i % width, i / width);
    else if (width >= height)
        gilbert(0, 0, width, 0, 0, height, order);
    else
        gilbert(0, 0, 0, height, width, 0, order);

    vector<unsigned char> img(pixels);
    long counts[256];
    for (long i = 0; i < pixels; i++) {
        auto center = static_cast<long>((static_cast<double>(i) + 0.5) * step);
        long start = clamp(center - w / 2, 0L, n - w);

        fill(begin(counts), end(counts), 0L);
        for (long k = start; k < start + w; k++)
            counts[data[k]]++;
        double sum = 0;
        for (long c : counts)
            sum += clog[c];
        double h = log2(dw) - sum / dw;

        int gray = hmax > 0 ? static_cast<int>(lround(255.0 * h / hmax)) : 0;
        auto [x, y] = order[i];
        img[y * width + x] = static_cast<unsigned char>(clamp(gray, 0, 255));
    }

    cout << "P5\n" << width << ' ' << height << "\n255\n";
    cout.write(reinterpret_cast<const char *>(img.data()), static_cast<streamsize>(img.size()));
    cout.flush();
    return cout ? 0 : 1;
}
