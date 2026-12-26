// imgtool: allocate, write, verify and delete ROM images with AOSP libfiemap.
// NOT COMPILED OR TESTED. Check signatures against your AOSP branch. Run as root.
#include <libfiemap/image_manager.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using android::fiemap::ImageManager;
using android::fiemap::IImageManager;

// Kept under dsu/ because libfiemap only allows unreliably pinned files there.
static const char* kPrefix = "dsu/test1";

// Compare or copy exactly `size` bytes.
static bool transfer(int in, int out, off_t size, bool verify) {
    std::vector<char> a(1 << 20), b(1 << 20);
    while (size > 0) {
        size_t n = size < (off_t)a.size() ? size : a.size();
        for (size_t got = 0; got < n;) {
            ssize_t r = read(in, a.data() + got, n - got);
            if (r <= 0) return false;
            got += r;
        }
        for (size_t done = 0; done < n;) {
            ssize_t r = verify ? read(out, b.data() + done, n - done)
                               : write(out, a.data() + done, n - done);
            if (r <= 0) return false;
            done += r;
        }
        if (verify && memcmp(a.data(), b.data(), n)) return false;
        size -= n;
    }
    return verify || fsync(out) == 0;
}

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    bool needs_file = cmd == "write" || cmd == "verify";
    if (!(needs_file && argc == 4) && !(cmd == "delete" && argc == 3)) {
        fprintf(stderr, "usage: imgtool write|verify NAME FILE | delete NAME\n");
        return 2;
    }
    const std::string name = argv[2];
    auto im = ImageManager::Open(kPrefix);
    if (!im) return 1;
    if (cmd == "delete") return im->DeleteBackingImage(name) ? 0 : 1;

    int in = open(argv[3], O_RDONLY | O_CLOEXEC);
    struct stat st;
    if (in < 0 || fstat(in, &st) || st.st_size <= 0) return 1;
    // write never overwrites an existing image
    if (cmd == "write") {
        if (im->BackingImageExists(name)) { fprintf(stderr, "image exists\n"); return 1; }
        if (!im->CreateBackingImage(name, st.st_size, IImageManager::CREATE_IMAGE_DEFAULT, nullptr)
                     .is_ok()) {
            fprintf(stderr, "create failed\n");
            return 1;
        }
    }
    std::string dev;
    if (!im->MapImageDevice(name, std::chrono::seconds(10), &dev)) return 1;
    int out = open(dev.c_str(), (cmd == "write" ? O_WRONLY : O_RDONLY) | O_CLOEXEC);
    bool ok = out >= 0 && transfer(in, out, st.st_size, cmd == "verify");
    if (out >= 0) close(out);
    close(in);
    ok = im->UnmapImageDevice(name) && ok;
    puts(ok ? "OK" : "FAILED");
    return ok ? 0 : 1;
}
