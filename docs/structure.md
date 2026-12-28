# Project Structure & Dev Commands

## Folder layout

```
.github/
├── pull_request_template.md     # pr format and pre-merge checks
└── workflows/ci.yml             # automated ci (build, cppcheck, tests, hygiene)
src/
├── main.cpp                     # entry point (--map <index>, --demo-test <dir>)
├── core/
│   ├── game_config.h            # shared constants, platform headers, texture ids
│   ├── game_engine.h / .cpp     # glfw window, delta_time loop, callbacks, demo mode
│   └── input_state.h / .cpp     # live polled wasd state
├── world/
│   ├── map_cell.h               # tile type, height, ceiling, and floor level
│   ├── map_theme.h              # theme settings struct
│   ├── theme_registry.h / .cpp  # registered map themes (maps 1-3)
│   ├── room_bounds.h            # room rectangle struct
│   ├── bsp_node.h / .cpp        # bsp partition tree node
│   ├── prop_manager.h / .cpp    # pillar placement, collision, and culled drawing
│   ├── map_generator.h / .cpp   # 160x160 procedural multi-floor map builder
│   └── game_map.h / .cpp        # heap-backed grid, smooth heights, collision, los
├── entities/
│   ├── player.h / .cpp          # movement, look, jump/gravity, ceiling clamp, health
│   ├── weapon.h / .cpp          # pistol recoil, cooldown, muzzle flash light
│   ├── lantern.h / .cpp         # flickering light0, fog, handheld overlay
│   ├── enemy.h / .cpp           # entity ai, wall sliding, shadow, billboard
│   └── enemy_manager.h / .cpp   # spawning, separation, 3d hitscan, sorted draw
└── rendering/
    ├── primitive_mesh.h / .cpp  # cube and sphere drawing helpers
    ├── bitmap_font.h / .cpp     # 5x7 bitmap font renderer (c++17 switch lookup)
    ├── texture_manager.h / .cpp # photo texture loader + procedural entity sprites
    ├── light_manager.h / .cpp   # nearest-6 dynamic mini-lights and fixtures
    ├── world_renderer.h / .cpp  # camera, smooth floors/ceilings, water, walls
    └── hud_renderer.h / .cpp    # crosshair, hit-marker, local radar, end screens
assets/
├── office_wall.jpg              # map 1 wallpaper texture
├── office_floor.jpg             # map 1 carpet texture
├── office_ceiling.jpg           # map 1 ceiling tile texture
├── garage_wall.jpg              # map 2 concrete panel texture
├── garage_floor.jpg             # map 2 asphalt texture
├── garage_ceiling.jpg           # map 2 concrete ceiling texture
├── pool_wall.jpg                # map 3 white ceramic tile texture
├── pool_floor.jpg               # map 3 aqua mosaic tile texture
├── pool_ceiling.jpg             # map 3 plaster ceiling texture
└── Enemy_sprite.jpeg            # stalker entity sprite
tests/
└── test_game.cpp                # automated stress, map, player, jump, and ai tests
third_party/
└── stb_image.h                  # single-header image loader
Makefile                         # build script for macos and linux
compile.txt                      # manual compile commands
```

## Make targets
- `make` — build `./IGN`
- `make run` — build and launch the game
- `make test` — build and run unit + stress tests (15s timeout guard)
- `make sanitize` — run tests with UBSan (and ASan on Linux)
- `make clean` — remove built binaries

## CLI flags
- `./IGN --map <0|1|2>` — start on a specific map instead of random rotation
- `./IGN --demo-test <output_dir>` — run automated landmark capture and print FPS stats
