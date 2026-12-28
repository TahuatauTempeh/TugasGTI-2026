#include "core/game_engine.h"

// constructor and destructor

// GameEngine::GameEngine()
// └── initializes window handles, mouse state, and demo flags
GameEngine::GameEngine()
    : window(nullptr),
      window_width(default_window_width),
      window_height(default_window_height),
      framebuffer_width(default_window_width),
      framebuffer_height(default_window_height),
      is_mouse_captured(true),
      first_mouse_sample(true),
      last_mouse_x(0.0),
      last_mouse_y(0.0),
      smoothed_fps(60.0f),
      hit_marker_timer(0.0f),
      demo_mode(false),
      demo_elapsed(0.0f),
      demo_shot_index(0),
      skip_fps_sample(false),
      current_theme_index(0),
      manual_theme_selected(false) {
}

// GameEngine::~GameEngine()
// └── destroys the glfw window and terminates glfw cleanly
GameEngine::~GameEngine() {
    if (window) {
        glfwDestroyWindow(window);
        window = nullptr;
    }
    glfwTerminate();
}

// lifecycle and configuration methods

// void GameEngine::enableDemoMode(const std::string &output_dir)
// └── enables a scripted live on-screen walkthrough that saves screenshots and prints fps
void GameEngine::enableDemoMode(const std::string &output_dir) {
    demo_mode = true;
    demo_output_dir = output_dir;
    demo_elapsed = 0.0f;
    demo_shot_index = 0;
}

// void GameEngine::setThemeIndex(int index)
// └── selects a specific map theme (disables random startup pick when set via --map)
void GameEngine::setThemeIndex(int index) {
    int count = theme_registry.getThemeCount();
    if (count <= 0) {
        current_theme_index = 0;
        return;
    }
    current_theme_index = ((index % count) + count) % count;
    manual_theme_selected = true;
}

// bool GameEngine::initialize()
// └── creates the glfw window with opengl 2.1, enables vsync, loads textures, and starts game
bool GameEngine::initialize() {
    if (!glfwInit()) {
        std::fprintf(stderr, "failed to initialize glfw\n");
        return false;
    }

    // request compatibility-profile opengl 2.1 for fixed-function rendering
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);

    window = glfwCreateWindow(window_width, window_height, "Imagine Getting Noclipped", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "failed to create glfw window\n");
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window);
    // enable vsync for tear-free smooth frame pacing
    glfwSwapInterval(1);

    // query actual retina framebuffer size for crisp rendering
    glfwGetFramebufferSize(window, &framebuffer_width, &framebuffer_height);
    glViewport(0, 0, framebuffer_width, framebuffer_height);

    // attach this engine instance and register all glfw callbacks
    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, GameEngine::framebufferSizeCallback);
    glfwSetKeyCallback(window, GameEngine::keyCallback);
    glfwSetMouseButtonCallback(window, GameEngine::mouseButtonCallback);
    glfwSetCursorPosCallback(window, GameEngine::cursorPosCallback);
    glfwSetWindowFocusCallback(window, GameEngine::windowFocusCallback);

    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_NORMALIZE);

    texture_manager.loadAll();
    if (!manual_theme_selected) {
        selectRandomTheme(false);
    }
    resetGame();

    if (demo_mode) {
        setMouseCaptured(false);
    }

    return true;
}

// void GameEngine::resetGame()
// └── resets player, weapon, lantern, input, map, lights, props, and rare entities
void GameEngine::resetGame() {
    const MapTheme &theme = theme_registry.getTheme(current_theme_index);

    input_state.clearAll();
    player.reset();
    weapon.reset();
    lantern.reset();
    hit_marker_timer = 0.0f;

    texture_manager.loadThemeTextures(theme);
    game_map.generate(theme, light_manager, prop_manager);

    // spawn in the first open tile inside the corner room with the longest sightline
    float best_yaw = 0.0f;
    int best_clear = -1;
    int best_cell_x = 1;
    int best_cell_z = 1;
    const float candidate_yaws[4] = {0.0f, 90.0f, 180.0f, 270.0f};
    const int dir_x[4] = {1, 0, -1, 0};
    const int dir_z[4] = {0, 1, 0, -1};

    for (int cell_z = 1; cell_z <= 2; cell_z++) {
        for (int cell_x = 1; cell_x <= 2; cell_x++) {
            if (game_map.isWall(cell_x, cell_z)) {
                continue;
            }
            for (int index = 0; index < 4; index++) {
                int clear_steps = 0;
                for (int step = 1; step <= 14; step++) {
                    if (game_map.isWall(cell_x + dir_x[index] * step, cell_z + dir_z[index] * step)) {
                        break;
                    }
                    clear_steps++;
                }
                if (clear_steps > best_clear) {
                    best_clear = clear_steps;
                    best_yaw = candidate_yaws[index];
                    best_cell_x = cell_x;
                    best_cell_z = cell_z;
                }
            }
        }
    }

    float spawn_x = (static_cast<float>(best_cell_x) + 0.5f) * cell_size;
    float spawn_z = (static_cast<float>(best_cell_z) + 0.5f) * cell_size;
    player.setPosition(spawn_x, spawn_z, game_map.getFloorHeightAt(spawn_x, spawn_z));
    player.setYawAngle(best_yaw);

    enemy_manager.spawnEnemies(game_map, prop_manager, player, theme.rare_enemy_count);
    if (demo_mode) {
        collectDemoViewpoints();
    } else {
        setMouseCaptured(true);
    }
}

// void GameEngine::run()
// └── runs the high-precision delta_time main loop until the window closes
void GameEngine::run() {
    double previous_time = glfwGetTime();
    int frame_count = 0;
    float min_fps = 10000.0f;
    float max_fps = 0.0f;
    double total_time = 0.0;

    while (!glfwWindowShouldClose(window)) {
        double current_time = glfwGetTime();
        float raw_delta = static_cast<float>(current_time - previous_time);
        previous_time = current_time;
        float delta_time = std::min(raw_delta, max_delta_time);

        if (raw_delta > 0.0001f && !skip_fps_sample) {
            float instant_fps = 1.0f / raw_delta;
            smoothed_fps += (instant_fps - smoothed_fps) * 0.1f;
            if (frame_count > 3) {
                min_fps = std::min(min_fps, instant_fps);
                max_fps = std::max(max_fps, instant_fps);
            }
            total_time += raw_delta;
        }
        skip_fps_sample = false;
        frame_count++;

        glfwPollEvents();

        if (demo_mode) {
            updateDemoScript(delta_time);
        } else {
            // poll real-time movement keys directly so nothing can ever get stuck
            input_state.pollWindow(window);
        }

        updateFrame(delta_time);
        renderFrame();
        glfwSwapBuffers(window);

        if (demo_mode && demo_elapsed >= 3.0f) {
            break;
        }
    }

    if (demo_mode && frame_count > 0 && total_time > 0.0) {
        float avg_fps = static_cast<float>(frame_count / total_time);
        std::printf("demo finished: frames=%d avg_fps=%.1f min_fps=%.1f max_fps=%.1f\n", frame_count, avg_fps, min_fps, max_fps);
    }
}

// private helpers

// bool GameEngine::isGameplayFrozen() const
// └── returns true only after death so players can keep exploring liminal maps freely
bool GameEngine::isGameplayFrozen() const {
    return player.isDead();
}

// void GameEngine::fireWeapon()
// └── attempts to fire the pistol and flashes the hit-marker when a shot hits an enemy
void GameEngine::fireWeapon() {
    if (weapon.tryFire()) {
        if (enemy_manager.processShot(player, game_map)) {
            hit_marker_timer = 0.22f;
        }
    }
}

// void GameEngine::setMouseCaptured(bool captured)
// └── toggles raw disabled cursor mode for stutter-free fps aiming
void GameEngine::setMouseCaptured(bool captured) {
    is_mouse_captured = captured;
    first_mouse_sample = true;

    if (window) {
        glfwSetInputMode(window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }
}

// void GameEngine::selectRandomTheme(bool avoid_current)
// └── rotates randomly across all registered maps, optionally skipping the current one
void GameEngine::selectRandomTheme(bool avoid_current) {
    int count = theme_registry.getThemeCount();
    if (count <= 1) {
        current_theme_index = 0;
        return;
    }

    int next_index = std::rand() % count;
    if (avoid_current && next_index == current_theme_index) {
        next_index = (next_index + 1 + (std::rand() % (count - 1))) % count;
    }
    current_theme_index = next_index;
}

// void GameEngine::updateFrame(float delta_time)
// └── advances simulation subsystems and rotates to a random map on reaching the exit
void GameEngine::updateFrame(float delta_time) {
    lantern.update(delta_time);
    light_manager.update(delta_time);
    weapon.update(delta_time);
    player.updateDamageFlash(delta_time);

    if (hit_marker_timer > 0.0f) {
        hit_marker_timer -= delta_time;
        if (hit_marker_timer < 0.0f) {
            hit_marker_timer = 0.0f;
        }
    }

    if (!isGameplayFrozen()) {
        player.update(input_state, game_map, prop_manager, delta_time);
        enemy_manager.updateAll(game_map, prop_manager, player, delta_time);

        if (!demo_mode && game_map.isExitAt(player.getX(), player.getZ())) {
            selectRandomTheme(true);
            resetGame();
        }
    }
}

// void GameEngine::renderFrame()
// └── renders the 3d world with theme lighting, mini-lights, props, overlays, and hud
void GameEngine::renderFrame() {
    const MapTheme &theme = game_map.getActiveTheme();
    if (lantern.isEnabled()) {
        glClearColor(theme.clear_color[0], theme.clear_color[1], theme.clear_color[2], 1.0f);
    } else {
        glClearColor(theme.clear_color[0] * 0.35f, theme.clear_color[1] * 0.35f, theme.clear_color[2] * 0.35f, 1.0f);
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 1. position camera and apply lantern, muzzle flash, and nearest mini-lights
    world_renderer.applyCamera(player, framebuffer_width, framebuffer_height);
    lantern.applyLightingAndFog(player, theme);
    weapon.applyMuzzleFlashLight(player);
    light_manager.applyNearestLights(player);

    // 2. draw 3d world geometry, glowing light fixtures, props, and rare entities
    world_renderer.drawFloorAndCeiling(game_map, player, texture_manager);
    world_renderer.drawMaze(game_map, player, texture_manager);
    prop_manager.drawAll(texture_manager.getTexture(TextureId::wall), player);
    light_manager.drawFixtures(player);
    enemy_manager.drawAll(player, lantern, texture_manager);

    // 3. disable fog before drawing first-person overlays and 2d hud
    glDisable(GL_FOG);
    lantern.drawOverlay(framebuffer_width, framebuffer_height, player.getWalkBobPhase(), player.getWalkBobAmount());
    weapon.drawOverlay(framebuffer_width, framebuffer_height, player.getWalkBobPhase(), player.getWalkBobAmount());

    float ui_scale = static_cast<float>(framebuffer_width) / static_cast<float>(window_width > 0 ? window_width : 1);
    bool is_victory = !player.isDead() && game_map.isExitAt(player.getX(), player.getZ());
    hud_renderer.draw(
        framebuffer_width,
        framebuffer_height,
        ui_scale,
        game_map,
        player,
        weapon,
        enemy_manager,
        lantern.isEnabled(),
        hit_marker_timer,
        smoothed_fps,
        is_victory
    );
}

// void GameEngine::collectDemoViewpoints()
// └── scans the generated map to find real atrium, hallway, ramp, and water/pit landmarks
void GameEngine::collectDemoViewpoints() {
    demo_viewpoints.clear();

    // viewpoint 1: spawn view
    demo_viewpoints.push_back({
        player.getX(),
        player.getZ(),
        game_map.getFloorHeightAt(player.getX(), player.getZ()),
        player.getYawAngle(),
        0.0f,
        "shot_1_spawn.ppm"
    });

    auto findOpenYaw = [&](int cell_x, int cell_z) -> float {
        const float yaws[4] = {0.0f, 90.0f, 180.0f, 270.0f};
        const int dx[4] = {1, 0, -1, 0};
        const int dz[4] = {0, 1, 0, -1};
        int best_clear = -1;
        float best_yaw = 0.0f;
        for (int dir = 0; dir < 4; dir++) {
            int clear_steps = 0;
            for (int step = 1; step <= 8; step++) {
                if (game_map.isWall(cell_x + dx[dir] * step, cell_z + dz[dir] * step)) {
                    break;
                }
                clear_steps++;
            }
            if (clear_steps > best_clear) {
                best_clear = clear_steps;
                best_yaw = yaws[dir];
            }
        }
        return best_yaw;
    };

    // viewpoint 2: open multi-story atrium room looking up at stacked balconies
    bool found_atrium = false;
    for (int z = 2; z < map_height - 2 && !found_atrium; z++) {
        for (int x = 2; x < map_width - 2 && !found_atrium; x++) {
            MapCell cell = game_map.getCell(x, z);
            if (cell.type == CellType::floor && cell.section_id == 3 && cell.visible_upper_floors >= 5) {
                float wx = (static_cast<float>(x) + 0.5f) * cell_size;
                float wz = (static_cast<float>(z) + 0.5f) * cell_size;
                if (!prop_manager.isBlockedByProp(wx, wz, player_collision_radius)) {
                    demo_viewpoints.push_back({wx, wz, cell.floor_height, findOpenYaw(x, z), 38.0f, "shot_2_atrium_room.ppm"});
                    found_atrium = true;
                }
            }
        }
    }

    // viewpoint 3: open multi-story atrium hallway looking forward and up
    bool found_hall = false;
    for (int z = 2; z < map_height - 2 && !found_hall; z++) {
        for (int x = 2; x < map_width - 2 && !found_hall; x++) {
            MapCell cell = game_map.getCell(x, z);
            if (cell.type == CellType::floor && cell.section_id == 0 && cell.visible_upper_floors >= 4) {
                float wx = (static_cast<float>(x) + 0.5f) * cell_size;
                float wz = (static_cast<float>(z) + 0.5f) * cell_size;
                demo_viewpoints.push_back({wx, wz, cell.floor_height, findOpenYaw(x, z), 26.0f, "shot_3_atrium_hallway.ppm"});
                found_hall = true;
            }
        }
    }

    // viewpoint 4: standing beside a ramp facing toward the sloped transition
    bool found_ramp = false;
    const int dx[4] = {1, 0, -1, 0};
    const int dz[4] = {0, 1, 0, -1};
    const float face_ramp_yaw[4] = {0.0f, 90.0f, 180.0f, 270.0f};
    for (int z = 2; z < map_height - 2 && !found_ramp; z++) {
        for (int x = 2; x < map_width - 2 && !found_ramp; x++) {
            MapCell cell = game_map.getCell(x, z);
            if (cell.type != CellType::floor) {
                continue;
            }
            for (int dir = 0; dir < 4; dir++) {
                MapCell neighbor = game_map.getCell(x + dx[dir], z + dz[dir]);
                bool is_ramp = (neighbor.type == CellType::ramp_north || neighbor.type == CellType::ramp_south
                    || neighbor.type == CellType::ramp_east || neighbor.type == CellType::ramp_west);
                if (is_ramp) {
                    float wx = (static_cast<float>(x) + 0.5f) * cell_size;
                    float wz = (static_cast<float>(z) + 0.5f) * cell_size;
                    if (!prop_manager.isBlockedByProp(wx, wz, player_collision_radius)) {
                        demo_viewpoints.push_back({wx, wz, cell.floor_height, face_ramp_yaw[dir], -6.0f, "shot_4_ramps.ppm"});
                        found_ramp = true;
                        break;
                    }
                }
            }
        }
    }

    // viewpoint 5: water pool room (map 3), or pit hole rim (map 2), or tall pillar hall (map 1)
    bool found_feature = false;
    for (int z = 2; z < map_height - 2 && !found_feature; z++) {
        for (int x = 2; x < map_width - 2 && !found_feature; x++) {
            MapCell cell = game_map.getCell(x, z);
            if (cell.type == CellType::water) {
                float wx = (static_cast<float>(x) + 0.5f) * cell_size;
                float wz = (static_cast<float>(z) + 0.5f) * cell_size;
                demo_viewpoints.push_back({wx, wz, cell.floor_height, findOpenYaw(x, z), -18.0f, "shot_5_feature.ppm"});
                found_feature = true;
            }
        }
    }
    if (!found_feature) {
        for (int z = 2; z < map_height - 2 && !found_feature; z++) {
            for (int x = 2; x < map_width - 2 && !found_feature; x++) {
                MapCell cell = game_map.getCell(x, z);
                if (cell.type != CellType::floor) {
                    continue;
                }
                for (int dir = 0; dir < 4; dir++) {
                    if (game_map.getCell(x + dx[dir], z + dz[dir]).type == CellType::pit_hole) {
                        float wx = (static_cast<float>(x) + 0.5f) * cell_size;
                        float wz = (static_cast<float>(z) + 0.5f) * cell_size;
                        demo_viewpoints.push_back({wx, wz, cell.floor_height, face_ramp_yaw[dir], -24.0f, "shot_5_feature.ppm"});
                        found_feature = true;
                        break;
                    }
                }
            }
        }
    }
    if (!found_feature) {
        for (int z = 2; z < map_height - 2 && !found_feature; z++) {
            for (int x = 2; x < map_width - 2 && !found_feature; x++) {
                MapCell cell = game_map.getCell(x, z);
                if (cell.type == CellType::floor && cell.section_id == 1) {
                    float wx = (static_cast<float>(x) + 0.5f) * cell_size;
                    float wz = (static_cast<float>(z) + 0.5f) * cell_size;
                    if (!prop_manager.isBlockedByProp(wx, wz, player_collision_radius)) {
                        demo_viewpoints.push_back({wx, wz, cell.floor_height, findOpenYaw(x, z), 0.0f, "shot_5_feature.ppm"});
                        found_feature = true;
                    }
                }
            }
        }
    }
}

// void GameEngine::updateDemoScript(float delta_time)
// └── visits real map landmarks (spawn, atrium room, atrium hallway, ramp, water/pit) and saves shots
void GameEngine::updateDemoScript(float delta_time) {
    demo_elapsed += delta_time;
    input_state.clearAll();

    if (demo_viewpoints.empty()) {
        return;
    }

    int slot = std::min(static_cast<int>(demo_elapsed / 0.55f), static_cast<int>(demo_viewpoints.size()) - 1);
    const DemoViewpoint &vp = demo_viewpoints[static_cast<size_t>(slot)];

    if (demo_shot_index == slot) {
        // turn on minimap from shot 2 onward so radar stays checked across landmarks
        if (slot == 1 && !hud_renderer.isMinimapVisible()) {
            hud_renderer.toggleMinimap();
        }
        player.setPosition(vp.pos_x, vp.pos_z, vp.floor_y);
        player.setYawAngle(vp.yaw_angle);
        player.rotateLook(0.0f, vp.pitch_angle - player.getPitchAngle());
    }

    float time_in_slot = demo_elapsed - static_cast<float>(slot) * 0.55f;
    if (slot == 0 && time_in_slot < 0.25f) {
        input_state.setMoveForward(true);
    } else {
        player.rotateLook(12.0f * delta_time, 0.0f);
    }

    if (demo_shot_index == slot && time_in_slot >= 0.30f) {
        saveScreenshotPpm((demo_output_dir + "/" + vp.file_name).c_str());
        demo_shot_index++;
    }
}

// void GameEngine::saveScreenshotPpm(const char *file_path) const
// └── reads the current opengl framebuffer and writes it as a binary ppm image
void GameEngine::saveScreenshotPpm(const char *file_path) const {
    if (framebuffer_width <= 0 || framebuffer_height <= 0) {
        return;
    }

    size_t row_bytes = static_cast<size_t>(framebuffer_width) * 3;
    std::vector<unsigned char> pixels(row_bytes * static_cast<size_t>(framebuffer_height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, framebuffer_width, framebuffer_height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    FILE *file = std::fopen(file_path, "wb");
    if (!file) {
        std::fprintf(stderr, "failed to save screenshot: %s\n", file_path);
        return;
    }

    std::fprintf(file, "P6\n%d %d\n255\n", framebuffer_width, framebuffer_height);
    // flip rows vertically because opengl origin is bottom-left
    for (int row = framebuffer_height - 1; row >= 0; row--) {
        std::fwrite(pixels.data() + static_cast<size_t>(row) * row_bytes, 1, row_bytes, file);
    }
    std::fclose(file);
    // exclude disk write frame from min_fps stats
    const_cast<GameEngine *>(this)->skip_fps_sample = true;
}

// event handlers invoked from static glfw callbacks

// void GameEngine::handleFramebufferResize(int width, int height)
// └── keeps framebuffer dimensions clamped and updates the opengl viewport
void GameEngine::handleFramebufferResize(int width, int height) {
    framebuffer_width = width > 0 ? width : 1;
    framebuffer_height = height > 0 ? height : 1;
    glViewport(0, 0, framebuffer_width, framebuffer_height);
}

// void GameEngine::handleKeyEvent(int key, int action)
// └── handles one-shot keyboard actions (quit, restart, lantern, minimap, cursor, shoot)
void GameEngine::handleKeyEvent(int key, int action) {
    if (action != GLFW_PRESS) {
        return;
    }

    if (key == GLFW_KEY_ESCAPE || key == GLFW_KEY_Q) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    } else if (key == GLFW_KEY_TAB) {
        setMouseCaptured(!is_mouse_captured);
    } else if (key == GLFW_KEY_R) {
        resetGame();
    } else if (key == GLFW_KEY_LEFT_BRACKET) {
        setThemeIndex(current_theme_index - 1);
        resetGame();
    } else if (key == GLFW_KEY_RIGHT_BRACKET) {
        setThemeIndex(current_theme_index + 1);
        resetGame();
    } else if (key == GLFW_KEY_F) {
        lantern.toggle();
    } else if (key == GLFW_KEY_M) {
        hud_renderer.toggleMinimap();
    } else if (key == GLFW_KEY_SPACE && !isGameplayFrozen()) {
        player.jump();
    }
}

// void GameEngine::handleMouseButton(int button, int action)
// └── re-locks cursor if unlocked, otherwise shoots on left mouse button press
void GameEngine::handleMouseButton(int button, int action) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && !isGameplayFrozen()) {
        if (!is_mouse_captured) {
            setMouseCaptured(true);
            return;
        }
        fireWeapon();
    }
}

// void GameEngine::handleCursorPosition(double pos_x, double pos_y)
// └── converts continuous raw mouse movement into smooth yaw and pitch deltas
void GameEngine::handleCursorPosition(double pos_x, double pos_y) {
    if (!is_mouse_captured || isGameplayFrozen()) {
        return;
    }

    if (first_mouse_sample) {
        last_mouse_x = pos_x;
        last_mouse_y = pos_y;
        first_mouse_sample = false;
        return;
    }

    double delta_x = pos_x - last_mouse_x;
    double delta_y = pos_y - last_mouse_y;
    last_mouse_x = pos_x;
    last_mouse_y = pos_y;

    player.rotateLook(
        static_cast<float>(delta_x) * mouse_sensitivity,
        static_cast<float>(-delta_y) * mouse_sensitivity
    );
}

// void GameEngine::handleWindowFocus(int focused)
// └── clears held keys on focus loss and prevents jump on refocus
void GameEngine::handleWindowFocus(int focused) {
    if (!focused) {
        input_state.clearAll();
        first_mouse_sample = true;
    } else {
        first_mouse_sample = true;
    }
}

// static glfw callback forwarders

// GameEngine *GameEngine::fromWindow(GLFWwindow *window)
// └── retrieves the GameEngine pointer attached to the glfw window
GameEngine *GameEngine::fromWindow(GLFWwindow *window) {
    return static_cast<GameEngine *>(glfwGetWindowUserPointer(window));
}

// void GameEngine::framebufferSizeCallback(GLFWwindow *window, int width, int height)
// └── forwards framebuffer resize events to GameEngine
void GameEngine::framebufferSizeCallback(GLFWwindow *window, int width, int height) {
    GameEngine *engine = fromWindow(window);
    if (engine) {
        engine->handleFramebufferResize(width, height);
    }
}

// void GameEngine::keyCallback(GLFWwindow *window, int key, int scancode, int action, int mods)
// └── forwards key press events to GameEngine
void GameEngine::keyCallback(GLFWwindow *window, int key, int scancode, int action, int mods) {
    (void)scancode;
    (void)mods;
    GameEngine *engine = fromWindow(window);
    if (engine) {
        engine->handleKeyEvent(key, action);
    }
}

// void GameEngine::mouseButtonCallback(GLFWwindow *window, int button, int action, int mods)
// └── forwards mouse click events to GameEngine
void GameEngine::mouseButtonCallback(GLFWwindow *window, int button, int action, int mods) {
    (void)mods;
    GameEngine *engine = fromWindow(window);
    if (engine) {
        engine->handleMouseButton(button, action);
    }
}

// void GameEngine::cursorPosCallback(GLFWwindow *window, double pos_x, double pos_y)
// └── forwards raw cursor motion events to GameEngine
void GameEngine::cursorPosCallback(GLFWwindow *window, double pos_x, double pos_y) {
    GameEngine *engine = fromWindow(window);
    if (engine) {
        engine->handleCursorPosition(pos_x, pos_y);
    }
}

// void GameEngine::windowFocusCallback(GLFWwindow *window, int focused)
// └── forwards window focus changes to GameEngine
void GameEngine::windowFocusCallback(GLFWwindow *window, int focused) {
    GameEngine *engine = fromWindow(window);
    if (engine) {
        engine->handleWindowFocus(focused);
    }
}
