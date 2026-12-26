// makes smaller copies of the pictures for the phone: phone_pictures <windows/data> <android/data>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"
#include <filesystem>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <algorithm>
namespace fs = std::filesystem;
int main(int, char** v) {
    std::vector<fs::path> f; for (auto& e : fs::directory_iterator(v[1])) f.push_back(e.path()); std::sort(f.begin(), f.end()); std::atomic<size_t> k{ 0 }; std::atomic<int> bad{ 0 }; std::vector<std::thread> th;
    if (FILE* l = fopen((std::string(v[2]) + "/files.txt").c_str(), "w")) { for (auto& p : f) fprintf(l, "%s\n", p.filename().string().c_str()); fclose(l); } // the app cannot list its own files
    for (int t = 0; t < 8; t++) th.emplace_back([&] { for (size_t i; (i = k++) < f.size();) { std::string n = f[i].filename().string(), o = std::string(v[2]) + "/" + n, e = f[i].extension().string(); int w = 0, h = 0, c = 0; bool pic = e == ".png" || e == ".jpg"; if (pic && !stbi_info(f[i].string().c_str(), &w, &h, &c)) { bad++; continue; }
        auto starts = [&](const char* s) { return n.rfind(s, 0) == 0; }; bool keep = starts("road") || starts("firfar") || starts("plane") || starts("deck") || starts("grip") || starts("grass"); int W = w, H = h; if (pic && !keep && std::max(w, h) >= 512) { W = w / 2; H = h / 2; }
        if (!pic || W == w) { fs::copy_file(f[i], o, fs::copy_options::overwrite_existing); continue; }
        unsigned char* p = stbi_load(f[i].string().c_str(), &w, &h, nullptr, c); if (!p) { bad++; continue; } std::vector<unsigned char> q((size_t)W * H * c); bool colour = n.find("_n.") == std::string::npos && n.find("_m.") == std::string::npos && n.find("_h.") == std::string::npos;
        if (colour && c >= 3) stbir_resize_uint8_srgb(p, w, h, 0, q.data(), W, H, 0, c == 4 ? STBIR_4CHANNEL : STBIR_RGB); else stbir_resize_uint8_linear(p, w, h, 0, q.data(), W, H, 0, c == 4 ? STBIR_4CHANNEL : (stbir_pixel_layout)c);
        if (e == ".jpg") stbi_write_jpg(o.c_str(), W, H, c, q.data(), 90); else stbi_write_png(o.c_str(), W, H, c, q.data(), 0); stbi_image_free(p); } });
    for (auto& t : th) t.join(); if (bad) printf("cannot read %d pictures\n", (int)bad); return bad ? 1 : 0;
}
