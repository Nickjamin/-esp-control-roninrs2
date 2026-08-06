"""
ArUco Marker Animator.

A Pygame-based simulation tool that generates and animates a predefined 
OpenCV ArUco marker within a configurable boundary. Designed to simulate 
physical marker translation for computer vision tracking tests without 
requiring hardware.

Modes of Operation:
    - PATTERN: Moves the marker in a predictable, continuous circular orbit.
    - RANDOM: Translates the marker linearly, reflecting off simulation 
      boundaries with randomized velocity variations.
    - TELEPORT: Periodically hides and reveals the marker at random 
      coordinates based on configurable visibility timers.

Dependencies:
    cv2, numpy, pygame, random, math, time

Keybindings:
    1, 2, 3     : Switch mode to PATTERN, RANDOM, or TELEPORT respectively.
    Up / Down   : Adjust the active mode's speed multiplier or timer.
    P           : Pause or unpause marker movement.
    A           : Toggle automatic teleportation (TELEPORT mode only).
    SPACE       : Execute a manual teleport step (if auto is disabled).
    [ / ]       : Decrease or increase the logical simulation bounds.
    F           : Toggle fullscreen rendering.
"""

import cv2
import numpy as np
import pygame
import random
import math
import time

# --- Configuration ---
PIXELS_PER_MM = 3.78 
MARKER_SIZE_MM = 50
MARKER_ID = 42
DICT_TYPE = cv2.aruco.DICT_4X4_50

FPS = 60

def create_aruco_surface(dict_type, marker_id, size_mm):
    size_pixels = int(size_mm * PIXELS_PER_MM)
    aruco_dict = cv2.aruco.getPredefinedDictionary(dict_type)
    
    marker_img = np.zeros((size_pixels, size_pixels), dtype=np.uint8)
    marker_img = cv2.aruco.generateImageMarker(aruco_dict, marker_id, size_pixels, marker_img, 1)
    
    marker_img = cv2.cvtColor(marker_img, cv2.COLOR_GRAY2RGB)
    surface = pygame.surfarray.make_surface(np.swapaxes(marker_img, 0, 1))
    return surface

class MarkerEntity:
    def __init__(self, surface, sim_w, sim_h):
        self.surface = surface
        self.rect = self.surface.get_rect()
        self.visible = True
        
        # Local coordinates relative to the simulation box
        self.x = sim_w / 2
        self.y = sim_h / 2
        
        # State variables
        self.t = 0.0
        self.mode = 'PATTERN' 
        self.pattern_speed = 1.0  
        self.is_paused = False
        
        # Random mode constraints
        self.vx = random.uniform(-250, 250)
        self.vy = random.uniform(-250, 250)
        self.max_speed = 600
        self.random_speed_mult = 1.0
        
        # Teleport mode constraints
        self.teleport_auto = True
        self.teleport_visible_time = 1.0 
        self.teleport_hidden_time = 0.25
        self.last_toggle = time.time()

        self.update_bounds(sim_w, sim_h)

    def update_bounds(self, sim_w, sim_h):
        self.sim_w = sim_w
        self.sim_h = sim_h
        
        # Center bounds restricting the physical edges of the marker
        self.min_cx = self.rect.width / 2
        self.max_cx = max(self.min_cx, sim_w - self.rect.width / 2)
        self.min_cy = self.rect.height / 2
        self.max_cy = max(self.min_cy, sim_h - self.rect.height / 2)

        self.radius_x = (self.max_cx - self.min_cx) / 2
        self.radius_y = (self.max_cy - self.min_cy) / 2
        self.radius = min(self.radius_x, self.radius_y)

        # Clamp current position if bounds shrunk below it
        self.x = max(self.min_cx, min(self.x, self.max_cx))
        self.y = max(self.min_cy, min(self.y, self.max_cy))

    def update(self, dt):
        if self.is_paused:
            return

        if self.mode == 'PATTERN':
            self.visible = True
            self.t += dt * self.pattern_speed 
            self.x = (self.sim_w / 2) + math.cos(self.t) * self.radius
            self.y = (self.sim_h / 2) + math.sin(self.t) * self.radius
            
        elif self.mode == 'RANDOM':
            self.visible = True
            self.x += self.vx * dt * self.random_speed_mult
            self.y += self.vy * dt * self.random_speed_mult
            
            if self.x < self.min_cx:
                self.x = self.min_cx
                self.vx *= -1
            elif self.x > self.max_cx:
                self.x = self.max_cx
                self.vx *= -1
                
            if self.y < self.min_cy:
                self.y = self.min_cy
                self.vy *= -1
            elif self.y > self.max_cy:
                self.y = self.max_cy
                self.vy *= -1
                
            self.vx += random.uniform(-50, 50)
            self.vy += random.uniform(-50, 50)
            
            speed = math.hypot(self.vx, self.vy)
            if speed > self.max_speed:
                self.vx = (self.vx / speed) * self.max_speed
                self.vy = (self.vy / speed) * self.max_speed
                
        elif self.mode == 'TELEPORT':
            if self.teleport_auto:
                current_time = time.time()
                if self.visible and (current_time - self.last_toggle >= self.teleport_visible_time):
                    self.visible = False
                    self.last_toggle = current_time
                elif not self.visible and (current_time - self.last_toggle >= self.teleport_hidden_time):
                    self.visible = True
                    self.x = random.uniform(self.min_cx, self.max_cx)
                    self.y = random.uniform(self.min_cy, self.max_cy)
                    self.last_toggle = current_time

    def get_draw_rect(self, offset_x, offset_y):
        self.rect.centerx = int(offset_x + self.x)
        self.rect.centery = int(offset_y + self.y)
        return self.rect

def main():
    pygame.init()
    pygame.font.init()
    
    # Initial Window State
    win_w, win_h = 1200, 800
    screen = pygame.display.set_mode((win_w, win_h), pygame.RESIZABLE)
    pygame.display.set_caption("ArUco Animator")
    fullscreen = False

    # Logical Simulation Size
    sim_w, sim_h = 800, 500

    clock = pygame.time.Clock()
    font = pygame.font.Font(None, 32) 
    font_small = pygame.font.Font(None, 24)

    marker_surface = create_aruco_surface(DICT_TYPE, MARKER_ID, MARKER_SIZE_MM)
    marker = MarkerEntity(marker_surface, sim_w, sim_h)

    running = True
    while running:
        dt = clock.tick(FPS) / 1000.0

        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False
            elif event.type == pygame.VIDEORESIZE:
                if not fullscreen:
                    win_w, win_h = event.w, event.h
                    screen = pygame.display.set_mode((win_w, win_h), pygame.RESIZABLE)
            
            elif event.type == pygame.KEYDOWN:
                # Mode selection
                if event.key == pygame.K_1:
                    marker.mode = 'PATTERN'
                elif event.key == pygame.K_2:
                    marker.mode = 'RANDOM'
                elif event.key == pygame.K_3:
                    marker.mode = 'TELEPORT'
                    marker.visible = True
                    marker.last_toggle = time.time()
                
                # Window & Sim Size Controls
                elif event.key == pygame.K_f:
                    fullscreen = not fullscreen
                    if fullscreen:
                        screen = pygame.display.set_mode((0, 0), pygame.FULLSCREEN)
                        win_w, win_h = screen.get_size()
                    else:
                        win_w, win_h = 1200, 800
                        screen = pygame.display.set_mode((win_w, win_h), pygame.RESIZABLE)
                elif event.key == pygame.K_LEFTBRACKET:
                    sim_w, sim_h = max(200, sim_w - 50), max(200, sim_h - 50)
                    marker.update_bounds(sim_w, sim_h)
                elif event.key == pygame.K_RIGHTBRACKET:
                    sim_w, sim_h = sim_w + 50, sim_h + 50
                    marker.update_bounds(sim_w, sim_h)

                # Teleport controls
                elif event.key == pygame.K_a:
                    marker.teleport_auto = not marker.teleport_auto
                    if not marker.teleport_auto:
                        marker.visible = True
                elif event.key == pygame.K_p:
                    marker.is_paused = not marker.is_paused
                elif event.key == pygame.K_SPACE:
                    if marker.mode == 'TELEPORT' and not marker.teleport_auto and not marker.is_paused:
                        marker.visible = True
                        marker.x = random.uniform(marker.min_cx, marker.max_cx)
                        marker.y = random.uniform(marker.min_cy, marker.max_cy)

                # Variable adjustment
                elif event.key == pygame.K_UP:
                    if marker.mode == 'PATTERN':
                        marker.pattern_speed += 0.5
                    elif marker.mode == 'RANDOM':
                        marker.random_speed_mult += 0.25
                    elif marker.mode == 'TELEPORT':
                        marker.teleport_visible_time += 0.25
                elif event.key == pygame.K_DOWN:
                    if marker.mode == 'PATTERN':
                        marker.pattern_speed -= 0.5
                    elif marker.mode == 'RANDOM':
                        marker.random_speed_mult = max(0.0, marker.random_speed_mult - 0.25)
                    elif marker.mode == 'TELEPORT':
                        marker.teleport_visible_time = max(0.25, marker.teleport_visible_time - 0.25)

        marker.update(dt)
        
        screen.fill((40, 40, 45)) 
        
        # Calculate viewport centering offsets
        offset_x = (win_w - sim_w) // 2
        offset_y = (win_h - sim_h) // 2
        
        # Draw the white padded background (+20px on all sides)
        white_rect = pygame.Rect(offset_x - 20, offset_y - 20, sim_w + 40, sim_h + 40)
        pygame.draw.rect(screen, (255, 255, 255), white_rect)

        # Draw Marker
        if marker.visible:
            draw_rect = marker.get_draw_rect(offset_x, offset_y)
            screen.blit(marker.surface, draw_rect)
        
        # 50mm Calibration Line (Pinned relative to the white box)
        line_len_px = int(50 * PIXELS_PER_MM)
        line_y = offset_y + sim_h + 40
        line_start_x = win_w // 2 - line_len_px // 2 + 200
        pygame.draw.line(screen, (100, 200, 100), (line_start_x, line_y), (line_start_x + line_len_px, line_y), 3)
        
        calib_text = font_small.render(f"50mm Calibration Line ({line_len_px}px)", True, (100, 200, 100))
        screen.blit(calib_text, (line_start_x + line_len_px + 15, line_y - 8))

        # UI Overlay - Top Left
        if marker.mode == 'PATTERN':
            ui_state = f"Speed Mod: {marker.pattern_speed:.1f}x"
        elif marker.mode == 'TELEPORT':
            mode_str = "AUTO" if marker.teleport_auto else "MANUAL"
            ui_state = f"Mode: {mode_str} | Vis Time: {marker.teleport_visible_time:.2f}s"
        else:
            ui_state = f"Speed Mod: {marker.random_speed_mult:.2f}x"
            
        pause_str = "[PAUSED] " if marker.is_paused else ""
        
        ui_text = f"{pause_str}Mode: {marker.mode} | {ui_state} | Box Size: {sim_w}x{sim_h}"
        text_surface = font.render(ui_text, True, (200, 200, 200))
        screen.blit(text_surface, (20, 20)) 

        # UI Overlay - Legend (Bottom Left)
        legend_str = "LEGEND: [1-3] Modes | [Up/Down] Speed/Time | [P] Pause | [A] Auto/Man | [SPACE] Step | [ ] Resize Box | [F] Fullscreen"
        legend_surf = font_small.render(legend_str, True, (150, 150, 150))
        screen.blit(legend_surf, (20, win_h - 30))

        pygame.display.flip()

    pygame.quit()

if __name__ == "__main__":
    main()