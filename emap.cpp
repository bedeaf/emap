// emap: draw a file's byte entropy as a grayscale PGM image.
//
// Each pixel stands for one slice of the file. Its gray level is the Shannon
// entropy of the bytes around that slice: black means every byte is the same,
// white means the bytes look random (compressed or encrypted data). Pixels
// follow a Hilbert curve by default, so bytes that sit close together in the
// file stay close together in the picture and sections show up as blobs
// instead of thin stripes.

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unistd.h>
#include <vector>

using namespace std;

[[noreturn]] static void usage() {
    cerr << "usage: emap [-s SIDE] [-w WINDOW] [-l] FILE > out.pgm\n"
            "  -s SIDE    image is SIDE x SIDE pixels, a power of two up to 8192 (default 256)\n"
            "  -w WINDOW  bytes measured around each pixel, 2..65536 (default 256)\n"
            "  -l         lay pixels out in rows instead of along a Hilbert curve\n";
    exit(2);
}

// Position d along a Hilbert curve -> (x, y) on an n x n grid, n a power of two.
static void hilbert(long n, long d, long &x, long &y) {
    x = y = 0;
    for (long s = 1; s < n; s *= 2) {
        long rx = 1 & (d / 2);
        long ry = 1 & (d ^ rx);
        if (ry == 0) {
            if (rx == 1) {
                x = s - 1 - x;
                y = s - 1 - y;
            }
            swap(x, y);
        }
        x += s * rx;
        y += s * ry;
        d /= 4;
    }
}

int main(int argc, char **argv) {
    long side = 256, window = 256;
    bool linear = false;
    for (int opt = 0; (opt = getopt(argc, argv, "s:w:l")) != -1;) {
        switch (opt) {
        case 's': side = atol(optarg); break;
        case 'w': window = atol(optarg); break;
        case 'l': linear = true; break;
        default: usage();
        }
    }
    if (optind != argc - 1)
        usage();
    if (side < 1 || side > 8192 || (side & (side - 1)) != 0) {
        cerr << "emap: SIDE must be a power of two up to 8192\n";
        return 2;
    }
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
    const double step = static_cast<double>(n) / static_cast<double>(side * side);

    const long pixels = side * side;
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
        long x = 0, y = 0;
        if (linear) {
            x = i % side;
            y = i / side;
        } else {
            hilbert(side, i, x, y);
        }
        img[y * side + x] = static_cast<unsigned char>(clamp(gray, 0, 255));
    }

    cout << "P5\n" << side << ' ' << side << "\n255\n";
    cout.write(reinterpret_cast<const char *>(img.data()), static_cast<streamsize>(img.size()));
    cout.flush();
    return cout ? 0 : 1;
}
