#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>

#include "rayforge/image.hpp"
#include "rayforge/renderer.hpp"

using namespace rayforge;

static void print_usage() {
  std::cout
      << "RayForge -- a physically-based ray tracer (C++17, zero deps)\n\n"
      << "Usage: rayforge [options]\n"
      << "  --scene <showcase|field>   scene preset (default showcase)\n"
      << "  --width <n>                image width, 16:9 (default 960)\n"
      << "  --height <n>               image height (default width*9/16)\n"
      << "  --samples <n>              samples per pixel (default 64)\n"
      << "  --depth <n>                max ray bounces (default 12)\n"
      << "  --threads <n>              render threads, 0=auto (default 0)\n"
      << "  --seed <n>                 RNG seed (default 42)\n"
      << "  --out <path>               output .png or .ppm "
         "(default showcase.png)\n"
      << "  --help                     this text\n";
}

int main(int argc, char** argv) {
  std::string scene_name = "showcase";
  std::string out_path = "showcase.png";
  RenderConfig config;
  bool height_set = false;

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    auto next = [&](const char* flag) -> std::string {
      if (i + 1 >= argc) {
        std::cerr << "missing value for " << flag << "\n";
        std::exit(2);
      }
      return argv[++i];
    };
    if (arg == "--help" || arg == "-h") { print_usage(); return 0; }
    else if (arg == "--scene") scene_name = next("--scene");
    else if (arg == "--out") out_path = next("--out");
    else if (arg == "--width") config.width = std::stoi(next("--width"));
    else if (arg == "--height") { config.height = std::stoi(next("--height")); height_set = true; }
    else if (arg == "--samples") config.samples_per_pixel = std::stoi(next("--samples"));
    else if (arg == "--depth") config.max_depth = std::stoi(next("--depth"));
    else if (arg == "--threads") config.threads = std::stoi(next("--threads"));
    else if (arg == "--seed") config.seed = std::stoull(next("--seed"));
    else { std::cerr << "unknown argument: " << arg << "\n"; print_usage(); return 2; }
  }
  if (!height_set) config.height = config.width * 9 / 16;
  if (config.width <= 0 || config.height <= 0 ||
      config.samples_per_pixel <= 0 || config.max_depth <= 0) {
    std::cerr << "width/height/samples/depth must be positive\n";
    return 2;
  }

  Scene scene;
  if (scene_name == "showcase") scene = make_showcase_scene();
  else if (scene_name == "field") scene = make_field_scene(config.seed);
  else { std::cerr << "unknown scene: " << scene_name << "\n"; return 2; }

  RenderResult result = render(scene, config);

  bool is_ppm = out_path.size() >= 4 &&
                out_path.compare(out_path.size() - 4, 4, ".ppm") == 0;
  std::vector<unsigned char> bytes =
      is_ppm ? encode_ppm(result.width, result.height, result.rgb)
             : encode_png(result.width, result.height, result.rgb);
  if (!write_file(out_path, bytes)) {
    std::cerr << "could not write " << out_path << "\n";
    return 1;
  }

  double rays_per_sec =
      result.seconds > 0 ? result.rays_traced / result.seconds : 0.0;
  std::cout << "scene=" << scene_name << " " << result.width << "x"
            << result.height << " spp=" << config.samples_per_pixel
            << " depth=" << config.max_depth
            << " threads=" << result.threads_used << " seed=" << config.seed
            << "\nrendered " << result.rays_traced << " rays in "
            << result.seconds << "s (" << static_cast<uint64_t>(rays_per_sec)
            << " rays/sec)\nwrote " << out_path << " (" << bytes.size()
            << " bytes)\n";
  return 0;
}
