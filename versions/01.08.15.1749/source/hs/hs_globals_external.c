/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"

/* ---------- prototypes */

extern byte ai_debug[];
extern byte ai_profile[];
extern byte allow_out_of_sync[];
extern byte breakable_surface_effect_enabled[];
extern byte cheat[];
extern byte collision_debug[];
extern byte collision_debug_features[];
extern byte collision_debug_flag_back_facing_surfaces[];
extern byte collision_debug_flag_front_facing_surfaces[];
extern byte collision_debug_flag_ignore_breakable_surfaces[];
extern byte collision_debug_flag_ignore_invisible_surfaces[];
extern byte collision_debug_flag_ignore_two_sided_surfaces[];
extern byte collision_debug_flag_media[];
extern byte collision_debug_flag_objects[];
extern byte collision_debug_flag_objects_bipeds[];
extern byte collision_debug_flag_objects_controls[];
extern byte collision_debug_flag_objects_equipment[];
extern byte collision_debug_flag_objects_light_fixtures[];
extern byte collision_debug_flag_objects_machines[];
extern byte collision_debug_flag_objects_placeholders[];
extern byte collision_debug_flag_objects_projectiles[];
extern byte collision_debug_flag_objects_scenery[];
extern byte collision_debug_flag_objects_vehicles[];
extern byte collision_debug_flag_objects_weapons[];
extern byte collision_debug_flag_skip_passthrough_bipeds[];
extern byte collision_debug_flag_structure[];
extern byte collision_debug_flag_try_to_keep_location_valid[];
extern byte collision_debug_flag_use_vehicle_physics[];
extern byte collision_debug_height[];
extern byte collision_debug_length[];
extern byte collision_debug_phantom_bsp[];
extern byte collision_debug_point[];
extern byte collision_debug_repeat[];
extern byte collision_debug_spray[];
extern byte collision_debug_vector[];
extern byte collision_debug_width[];
extern byte collision_log_detailed[];
extern byte collision_log_extended[];
extern byte collision_log_render_enable[];
extern byte collision_log_time[];
extern byte collision_log_totals_only[];
extern byte console_dump_to_file[];
extern byte controls_enable_crouch[];
extern byte controls_enable_doubled_spin[];
extern byte controls_swap_doubled_spin_state[];
extern byte controls_swapped[];
extern byte debug_bink[];
extern byte debug_biped_limp_body_disable[];
extern byte debug_biped_physics[];
extern byte debug_biped_skip_collision[];
extern byte debug_biped_skip_update[];
extern byte debug_bsp[];
extern byte debug_camera[];
extern byte debug_collision_skip_objects[];
extern byte debug_collision_skip_vectors[];
extern byte debug_damage[];
extern byte debug_damage_taken[];
extern byte debug_decals[];
extern byte debug_detail_objects[];
extern byte debug_effects_nonviolent[];
extern byte debug_fog_planes[];
extern byte debug_force_frame_rate_update[];
extern byte debug_frame_rate[];
extern byte debug_game_save[];
extern byte debug_inactive_objects[];
extern byte debug_input[];
extern byte debug_input_target[];
extern byte debug_leaf_index[];
extern byte debug_leaf_portal_index[];
extern byte debug_leaf_portals[];
extern byte debug_lights[];
extern byte debug_looping_sound[];
extern byte debug_material_effects[];
extern byte debug_motion_sensor_draw_all_units[];
extern byte debug_no_drawing[];
extern byte debug_no_frustum_clip[];
extern byte debug_object_garbage_collection[];
extern byte debug_object_lights[];
extern byte debug_objects[];
extern byte debug_objects_biped_autoaim_pills[];
extern byte debug_objects_biped_physics_pills[];
extern byte debug_objects_bounding_spheres[];
extern byte debug_objects_collision_models[];
extern byte debug_objects_devices[];
extern byte debug_objects_names[];
extern byte debug_objects_pathfinding_spheres[];
extern byte debug_objects_physics[];
extern byte debug_objects_position_velocity[];
extern byte debug_objects_root_node[];
extern byte debug_objects_unit_mouth_apeture[];
extern byte debug_objects_unit_seats[];
extern byte debug_objects_unit_vectors[];
extern byte debug_objects_vehicle_powered_mass_points[];
extern byte debug_obstacle_path[];
extern byte debug_obstacle_path_goal_point[];
extern byte debug_obstacle_path_goal_surface_index[];
extern byte debug_obstacle_path_on_failure[];
extern byte debug_obstacle_path_start_point[];
extern byte debug_obstacle_path_start_surface_index[];
extern byte debug_permanent_decals[];
extern byte debug_physics_disable_penetration_freeze[];
extern byte debug_player[];
extern byte debug_player_color[];
extern byte debug_point_physics[];
extern byte debug_portals[];
extern byte debug_recording[];
extern byte debug_recording_newlines[];
extern byte debug_render_freeze[];
extern byte debug_render_player_teleport[];
extern byte debug_scripting[];
extern byte debug_sound[];
extern byte debug_sound_cache[];
extern byte debug_sound_channels[];
extern byte debug_sound_environment[];
extern byte debug_sprites[];
extern byte debug_structure[];
extern byte debug_texture_cache[];
extern byte debug_trigger_volumes[];
extern byte debug_unit_all_animations[];
extern byte debug_unit_animations[];
extern byte debug_unit_illumination[];
extern byte decals_enabled[];
extern byte director_camera_switch_fast[];
extern byte display_framerate[];
extern byte display_precache_progress[];
extern byte display_vblank_deltas[];
extern byte effects_corpse_nonviolent[];
extern byte find_all_fucked_up_shit[];
extern byte global_connection_dont_timeout[];
extern byte global_frame_rate_throttle[];
extern byte global_screenshot_count[];
extern byte global_screenshot_size[];
extern byte hs_model_animation_bullshit[];
extern byte hs_model_animation_compression_enabled[];
extern byte hs_model_animation_data_compressed_size[];
extern byte hs_model_animation_data_compression_savings_in_bytes[];
extern byte hs_model_animation_data_compression_savings_in_bytes_at_import[];
extern byte hs_model_animation_data_compression_savings_in_percent[];
extern byte hs_model_animation_data_uncompressed_size[];
extern byte loud_dialog_hack[];
extern byte object_light_ambient_base[];
extern byte object_light_ambient_scale[];
extern byte object_light_interpolate[];
extern byte object_light_secondary_scale[];
extern byte player_autoaim_flag[];
extern byte player_look_pitch_rate[];
extern byte player_look_yaw_rate[];
extern byte player_magnetism_flag[];
extern byte player_spawn_count[];
extern byte profile_display[];
extern byte profile_dump_frames[];
extern byte profile_dump_lost_frames[];
extern byte profile_graph[];
extern byte profile_timebase_ticks[];
extern byte rasterizer_debug_options[];
extern byte rasterizer_globals[];
extern byte recover_saved_games_hack[];
extern byte render_camera_debug_this_fucking_frustum[];
extern byte render_contrails_enabled[];
extern byte render_model_index_counts[];
extern byte render_model_markers[];
extern byte render_model_no_geometry[];
extern byte render_model_nodes[];
extern byte render_model_vertex_counts[];
extern byte render_particle_systems_enabled[];
extern byte render_particles_enabled[];
extern byte render_shadows[];
extern byte render_weather_particle_systems_enabled[];
extern byte rider_ejection[];
extern byte sound_gain_under_dialog[];
extern byte structures_use_pvs_for_vs[];
extern byte stun_enable[];
extern byte temporary_hud[];
extern byte terminal_render_enable[];
extern byte texture_cache_debug_options[];
extern byte weather[];

/* ---------- globals */

static struct hs_global_external screenshot_size_global = { "screenshot_size", _hs_type_short_integer, global_screenshot_size };
static struct hs_global_external screenshot_count_global = { "screenshot_count", _hs_type_short_integer, global_screenshot_count };
static struct hs_global_external player_spawn_count_global = { "player_spawn_count", _hs_type_short_integer, player_spawn_count };
static struct hs_global_external framerate_throttle_global = { "framerate_throttle", _hs_type_boolean, global_frame_rate_throttle };
static struct hs_global_external framerate_lock_global = { "framerate_lock", _hs_type_boolean, debug_force_frame_rate_update };
static struct hs_global_external debug_framerate_global = { "debug_framerate", _hs_type_boolean, debug_frame_rate };
static struct hs_global_external display_framerate_global = { "display_framerate", _hs_type_boolean, display_framerate };
static struct hs_global_external display_vblank_deltas_global = { "display_vblank_deltas", _hs_type_boolean, display_vblank_deltas };
static struct hs_global_external display_precache_progress_global = { "display_precache_progress", _hs_type_boolean, display_precache_progress };
static struct hs_global_external debug_game_save_global = { "debug_game_save", _hs_type_boolean, debug_game_save };
static struct hs_global_external terminal_render_global = { "terminal_render", _hs_type_boolean, terminal_render_enable };
static struct hs_global_external console_dump_to_file_global = { "console_dump_to_file", _hs_type_boolean, console_dump_to_file };
static struct hs_global_external rasterizer_near_clip_distance_global = { "rasterizer_near_clip_distance", _hs_type_real, (byte *)&rasterizer_globals + 0x44 };
static struct hs_global_external rasterizer_far_clip_distance_global = { "rasterizer_far_clip_distance", _hs_type_real, (byte *)&rasterizer_globals + 0x48 };
static struct hs_global_external rasterizer_first_person_weapon_near_clip_distance_global = { "rasterizer_first_person_weapon_near_clip_distance", _hs_type_real, (byte *)&rasterizer_globals + 0x4c };
static struct hs_global_external rasterizer_first_person_weapon_far_clip_distance_global = { "rasterizer_first_person_weapon_far_clip_distance", _hs_type_real, (byte *)&rasterizer_globals + 0x50 };
static struct hs_global_external rasterizer_pushbuffer_size_global = { "rasterizer_pushbuffer_size", _hs_type_short_integer, (byte *)&rasterizer_globals + 0x38 };
static struct hs_global_external rasterizer_pushbuffer_kickoff_size_global = { "rasterizer_pushbuffer_kickoff_size", _hs_type_short_integer, (byte *)&rasterizer_globals + 0x3a };
static struct hs_global_external rasterizer_floating_point_zbuffer_global = { "rasterizer_floating_point_zbuffer", _hs_type_boolean, (byte *)&rasterizer_globals + 0x3c };
static struct hs_global_external rasterizer_framerate_throttle_global = { "rasterizer_framerate_throttle", _hs_type_boolean, (byte *)&rasterizer_globals + 0x3d };
static struct hs_global_external rasterizer_framerate_stabilization_global = { "rasterizer_framerate_stabilization", _hs_type_boolean, (byte *)&rasterizer_globals + 0x3e };
static struct hs_global_external rasterizer_refresh_rate_global = { "rasterizer_refresh_rate", _hs_type_short_integer, (byte *)&rasterizer_globals + 0x40 };
static struct hs_global_external rasterizer_frame_bounds_left_global = { "rasterizer_frame_bounds_left", _hs_type_short_integer, (byte *)&rasterizer_globals + 0xe };
static struct hs_global_external rasterizer_frame_bounds_right_global = { "rasterizer_frame_bounds_right", _hs_type_short_integer, (byte *)&rasterizer_globals + 0x12 };
static struct hs_global_external rasterizer_frame_bounds_top_global = { "rasterizer_frame_bounds_top", _hs_type_short_integer, (byte *)&rasterizer_globals + 0xc };
static struct hs_global_external rasterizer_frame_bounds_bottom_global = { "rasterizer_frame_bounds_bottom", _hs_type_short_integer, (byte *)&rasterizer_globals + 0x10 };
static struct hs_global_external rasterizer_stats_global = { "rasterizer_stats", _hs_type_short_integer, (byte *)&rasterizer_debug_options + 0x2 };
static struct hs_global_external rasterizer_mode_global = { "rasterizer_mode", _hs_type_short_integer, (byte *)&rasterizer_debug_options + 0x4 };
static struct hs_global_external rasterizer_wireframe_global = { "rasterizer_wireframe", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x6 };
static struct hs_global_external rasterizer_smart_global = { "rasterizer_smart", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x62 };
static struct hs_global_external rasterizer_debug_model_vertices_global = { "rasterizer_debug_model_vertices", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x7 };
static struct hs_global_external rasterizer_debug_model_lod_global = { "rasterizer_debug_model_lod", _hs_type_short_integer, (byte *)&rasterizer_debug_options + 0x8 };
static struct hs_global_external rasterizer_debug_transparents_global = { "rasterizer_debug_transparents", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0xa };
static struct hs_global_external rasterizer_debug_meter_shader_global = { "rasterizer_debug_meter_shader", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0xb };
static struct hs_global_external rasterizer_models_global = { "rasterizer_models", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0xc };
static struct hs_global_external rasterizer_model_transparents_global = { "rasterizer_model_transparents", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0xd };
static struct hs_global_external rasterizer_draw_first_person_weapon_first_global = { "rasterizer_draw_first_person_weapon_first", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0xe };
static struct hs_global_external rasterizer_stencil_mask_global = { "rasterizer_stencil_mask", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0xf };
static struct hs_global_external rasterizer_environment_global = { "rasterizer_environment", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x10 };
static struct hs_global_external rasterizer_environment_lightmaps_global = { "rasterizer_environment_lightmaps", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x11 };
static struct hs_global_external rasterizer_environment_shadows_global = { "rasterizer_environment_shadows", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x12 };
static struct hs_global_external rasterizer_environment_diffuse_lights_global = { "rasterizer_environment_diffuse_lights", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x13 };
static struct hs_global_external rasterizer_environment_diffuse_textures_global = { "rasterizer_environment_diffuse_textures", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x14 };
static struct hs_global_external rasterizer_environment_decals_global = { "rasterizer_environment_decals", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x15 };
static struct hs_global_external rasterizer_environment_specular_lights_global = { "rasterizer_environment_specular_lights", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x16 };
static struct hs_global_external rasterizer_environment_specular_lightmaps_global = { "rasterizer_environment_specular_lightmaps", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x17 };
static struct hs_global_external rasterizer_environment_reflection_lightmap_mask_global = { "rasterizer_environment_reflection_lightmap_mask", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x18 };
static struct hs_global_external rasterizer_environment_reflection_mirrors_global = { "rasterizer_environment_reflection_mirrors", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x19 };
static struct hs_global_external rasterizer_environment_reflections_global = { "rasterizer_environment_reflections", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x1a };
static struct hs_global_external rasterizer_environment_transparents_global = { "rasterizer_environment_transparents", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x1b };
static struct hs_global_external rasterizer_environment_fog_global = { "rasterizer_environment_fog", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x1c };
static struct hs_global_external rasterizer_environment_fog_screen_global = { "rasterizer_environment_fog_screen", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x1d };
static struct hs_global_external rasterizer_water_global = { "rasterizer_water", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x1e };
static struct hs_global_external rasterizer_lens_flares_global = { "rasterizer_lens_flares", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x1f };
static struct hs_global_external rasterizer_dynamic_unlit_geometry_global = { "rasterizer_dynamic_unlit_geometry", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x20 };
static struct hs_global_external rasterizer_dynamic_lit_geometry_global = { "rasterizer_dynamic_lit_geometry", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x21 };
static struct hs_global_external rasterizer_dynamic_screen_geometry_global = { "rasterizer_dynamic_screen_geometry", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x22 };
static struct hs_global_external rasterizer_hud_motion_sensor_global = { "rasterizer_hud_motion_sensor", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x23 };
static struct hs_global_external rasterizer_detail_objects_global = { "rasterizer_detail_objects", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x24 };
static struct hs_global_external rasterizer_debug_geometry_global = { "rasterizer_debug_geometry", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x25 };
static struct hs_global_external rasterizer_debug_geometry_multipass_global = { "rasterizer_debug_geometry_multipass", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x26 };
static struct hs_global_external rasterizer_fog_atmosphere_global = { "rasterizer_fog_atmosphere", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x27 };
static struct hs_global_external rasterizer_fog_plane_global = { "rasterizer_fog_plane", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x28 };
static struct hs_global_external rasterizer_bump_mapping_global = { "rasterizer_bump_mapping", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x29 };
static struct hs_global_external rasterizer_lightmap_ambient_global = { "rasterizer_lightmap_ambient", _hs_type_real, (byte *)&rasterizer_debug_options + 0x2c };
static struct hs_global_external rasterizer_lightmap_mode_global = { "rasterizer_lightmap_mode", _hs_type_short_integer, (byte *)&rasterizer_globals + 0x60 };
static struct hs_global_external rasterizer_lightmaps_incident_radiosity_global = { "rasterizer_lightmaps_incident_radiosity", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x34 };
static struct hs_global_external rasterizer_lightmaps_filtering_global = { "rasterizer_lightmaps_filtering", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x35 };
static struct hs_global_external rasterizer_model_lighting_ambient_global = { "rasterizer_model_lighting_ambient", _hs_type_real, (byte *)&rasterizer_debug_options + 0x38 };
static struct hs_global_external rasterizer_environment_alpha_testing_global = { "rasterizer_environment_alpha_testing", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x3c };
static struct hs_global_external rasterizer_environment_specular_mask_global = { "rasterizer_environment_specular_mask", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x3d };
static struct hs_global_external rasterizer_shadows_convolution_global = { "rasterizer_shadows_convolution", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x3e };
static struct hs_global_external rasterizer_shadows_debug_global = { "rasterizer_shadows_debug", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x3f };
static struct hs_global_external rasterizer_water_mipmapping_global = { "rasterizer_water_mipmapping", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x40 };
static struct hs_global_external rasterizer_active_camouflage_global = { "rasterizer_active_camouflage", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x41 };
static struct hs_global_external rasterizer_active_camouflage_multipass_global = { "rasterizer_active_camouflage_multipass", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x42 };
static struct hs_global_external rasterizer_plasma_energy_global = { "rasterizer_plasma_energy", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x43 };
static struct hs_global_external rasterizer_lens_flares_occlusion_global = { "rasterizer_lens_flares_occlusion", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x44 };
static struct hs_global_external rasterizer_lens_flares_occlusion_debug_global = { "rasterizer_lens_flares_occlusion_debug", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x45 };
static struct hs_global_external rasterizer_ray_of_buddha_global = { "rasterizer_ray_of_buddha", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x46 };
static struct hs_global_external rasterizer_screen_flashes_global = { "rasterizer_screen_flashes", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x47 };
static struct hs_global_external rasterizer_screen_effects_global = { "rasterizer_screen_effects", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x48 };
static struct hs_global_external rasterizer_DXTC_noise_global = { "rasterizer_DXTC_noise", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x49 };
static struct hs_global_external rasterizer_soft_filter_global = { "rasterizer_soft_filter", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x4a };
static struct hs_global_external rasterizer_secondary_render_target_debug_global = { "rasterizer_secondary_render_target_debug", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x4b };
static struct hs_global_external rasterizer_profile_log_global = { "rasterizer_profile_log", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x4c };
static struct hs_global_external rasterizer_detail_objects_offset_multiplier_global = { "rasterizer_detail_objects_offset_multiplier", _hs_type_real, (byte *)&rasterizer_debug_options + 0x50 };
static struct hs_global_external rasterizer_zbias_global = { "rasterizer_zbias", _hs_type_long_integer, (byte *)&rasterizer_debug_options + 0x54 };
static struct hs_global_external rasterizer_zoffset_global = { "rasterizer_zoffset", _hs_type_real, (byte *)&rasterizer_debug_options + 0x58 };
static struct hs_global_external force_all_player_views_to_default_player_global = { "force_all_player_views_to_default_player", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x5c };
static struct hs_global_external rasterizer_safe_frame_bounds_global = { "rasterizer_safe_frame_bounds", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x5d };
static struct hs_global_external freeze_flying_camera_global = { "freeze_flying_camera", _hs_type_short_integer, (byte *)&rasterizer_debug_options + 0x5e };
static struct hs_global_external rasterizer_zsprites_global = { "rasterizer_zsprites", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x60 };
static struct hs_global_external rasterizer_filthy_decal_fog_hack_global = { "rasterizer_filthy_decal_fog_hack", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x61 };
static struct hs_global_external rasterizer_splitscreen_VB_optimization_global = { "rasterizer_splitscreen_VB_optimization", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x63 };
static struct hs_global_external rasterizer_profile_print_locks_global = { "rasterizer_profile_print_locks", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x64 };
static struct hs_global_external rasterizer_profile_objectlock_time_global = { "rasterizer_profile_objectlock_time", _hs_type_real, (byte *)&rasterizer_debug_options + 0x68 };
static struct hs_global_external pad3_global = { "pad3", _hs_type_short_integer, (byte *)&rasterizer_debug_options + 0x32 };
static struct hs_global_external pad3_scale_global = { "pad3_scale", _hs_type_real, (byte *)&rasterizer_debug_options + 0x6c };
static struct hs_global_external f0_global = { "f0", _hs_type_real, (byte *)&rasterizer_debug_options + 0x70 };
static struct hs_global_external f1_global = { "f1", _hs_type_real, (byte *)&rasterizer_debug_options + 0x74 };
static struct hs_global_external f2_global = { "f2", _hs_type_real, (byte *)&rasterizer_debug_options + 0x78 };
static struct hs_global_external f3_global = { "f3", _hs_type_real, (byte *)&rasterizer_debug_options + 0x7c };
static struct hs_global_external f4_global = { "f4", _hs_type_real, (byte *)&rasterizer_debug_options + 0x80 };
static struct hs_global_external f5_global = { "f5", _hs_type_real, (byte *)&rasterizer_debug_options + 0x84 };
static struct hs_global_external rasterizer_transparent_pixel_counter_global = { "rasterizer_transparent_pixel_counter", _hs_type_boolean, (byte *)&rasterizer_debug_options + 0x89 };
static struct hs_global_external debug_no_frustum_clip_global = { "debug_no_frustum_clip", _hs_type_boolean, debug_no_frustum_clip };
static struct hs_global_external debug_frustum_global = { "debug_frustum", _hs_type_boolean, render_camera_debug_this_fucking_frustum };
static struct hs_global_external debug_bink_global = { "debug_bink", _hs_type_boolean, debug_bink };
static struct hs_global_external recover_saved_games_hack_global = { "recover_saved_games_hack", _hs_type_boolean, recover_saved_games_hack };
static struct hs_global_external radiosity_quality_global = { "radiosity_quality", _hs_type_short_integer, NULL };
static struct hs_global_external radiosity_step_count_global = { "radiosity_step_count", _hs_type_short_integer, NULL };
static struct hs_global_external radiosity_lines_global = { "radiosity_lines", _hs_type_boolean, NULL };
static struct hs_global_external radiosity_normals_global = { "radiosity_normals", _hs_type_boolean, NULL };
static struct hs_global_external structures_use_pvs_for_vs_global = { "structures_use_pvs_for_vs", _hs_type_boolean, structures_use_pvs_for_vs };
static struct hs_global_external debug_detail_objects_global = { "debug_detail_objects", _hs_type_boolean, debug_detail_objects };
static struct hs_global_external debug_texture_cache_global = { "debug_texture_cache", _hs_type_boolean, debug_texture_cache };
static struct hs_global_external temporary_hud_global = { "temporary_hud", _hs_type_boolean, temporary_hud };
static struct hs_global_external debug_object_garbage_collection_global = { "debug_object_garbage_collection", _hs_type_boolean, debug_object_garbage_collection };
static struct hs_global_external debug_render_freeze_global = { "debug_render_freeze", _hs_type_boolean, debug_render_freeze };
static struct hs_global_external debug_no_drawing_global = { "debug_no_drawing", _hs_type_boolean, debug_no_drawing };
static struct hs_global_external debug_input_target_global = { "debug_input_target", _hs_type_short_integer, debug_input_target };
static struct hs_global_external debug_leaf_index_global = { "debug_leaf_index", _hs_type_long_integer, debug_leaf_index };
static struct hs_global_external debug_leaf_portal_index_global = { "debug_leaf_portal_index", _hs_type_long_integer, debug_leaf_portal_index };
static struct hs_global_external debug_leaf_portals_global = { "debug_leaf_portals", _hs_type_boolean, debug_leaf_portals };
static struct hs_global_external debug_unit_all_animations_global = { "debug_unit_all_animations", _hs_type_boolean, debug_unit_all_animations };
static struct hs_global_external debug_unit_animations_global = { "debug_unit_animations", _hs_type_boolean, debug_unit_animations };
static struct hs_global_external debug_unit_illumination_global = { "debug_unit_illumination", _hs_type_boolean, debug_unit_illumination };
static struct hs_global_external debug_damage_taken_global = { "debug_damage_taken", _hs_type_boolean, debug_damage_taken };
static struct hs_global_external cheat_deathless_player_global = { "cheat_deathless_player", _hs_type_boolean, cheat };
static struct hs_global_external cheat_jetpack_global = { "cheat_jetpack", _hs_type_boolean, (byte *)&cheat + 0x1 };
static struct hs_global_external cheat_infinite_ammo_global = { "cheat_infinite_ammo", _hs_type_boolean, (byte *)&cheat + 0x2 };
static struct hs_global_external cheat_bottomless_clip_global = { "cheat_bottomless_clip", _hs_type_boolean, (byte *)&cheat + 0x9 };
static struct hs_global_external cheat_bump_possession_global = { "cheat_bump_possession", _hs_type_boolean, (byte *)&cheat + 0x3 };
static struct hs_global_external cheat_super_jump_global = { "cheat_super_jump", _hs_type_boolean, (byte *)&cheat + 0x4 };
static struct hs_global_external cheat_reflexive_damage_effects_global = { "cheat_reflexive_damage_effects", _hs_type_boolean, (byte *)&cheat + 0x5 };
static struct hs_global_external cheat_medusa_global = { "cheat_medusa", _hs_type_boolean, (byte *)&cheat + 0x6 };
static struct hs_global_external cheat_omnipotent_global = { "cheat_omnipotent", _hs_type_boolean, (byte *)&cheat + 0x7 };
static struct hs_global_external cheat_controller_global = { "cheat_controller", _hs_type_boolean, (byte *)&cheat + 0x8 };
static struct hs_global_external effects_corpse_nonviolent_global = { "effects_corpse_nonviolent", _hs_type_boolean, effects_corpse_nonviolent };
static struct hs_global_external debug_effects_nonviolent_global = { "debug_effects_nonviolent", _hs_type_boolean, debug_effects_nonviolent };
static struct hs_global_external debug_sound_cache_global = { "debug_sound_cache", _hs_type_boolean, debug_sound_cache };
static struct hs_global_external debug_sound_global = { "debug_sound", _hs_type_boolean, debug_sound };
static struct hs_global_external debug_looping_sound_global = { "debug_looping_sound", _hs_type_boolean, debug_looping_sound };
static struct hs_global_external debug_sound_channels_global = { "debug_sound_channels", _hs_type_boolean, debug_sound_channels };
static struct hs_global_external loud_dialog_hack_global = { "loud_dialog_hack", _hs_type_boolean, loud_dialog_hack };
static struct hs_global_external sound_gain_under_dialog_global = { "sound_gain_under_dialog", _hs_type_real, sound_gain_under_dialog };
static struct hs_global_external debug_sound_environment_global = { "debug_sound_environment", _hs_type_boolean, debug_sound_environment };
static struct hs_global_external object_light_ambient_base_global = { "object_light_ambient_base", _hs_type_real, object_light_ambient_base };
static struct hs_global_external object_light_ambient_scale_global = { "object_light_ambient_scale", _hs_type_real, object_light_ambient_scale };
static struct hs_global_external object_light_secondary_scale_global = { "object_light_secondary_scale", _hs_type_real, object_light_secondary_scale };
static struct hs_global_external object_light_interpolate_global = { "object_light_interpolate", _hs_type_boolean, object_light_interpolate };
static struct hs_global_external rider_ejection_global = { "rider_ejection", _hs_type_boolean, rider_ejection };
static struct hs_global_external stun_enable_global = { "stun_enable", _hs_type_boolean, stun_enable };
static struct hs_global_external collision_log_render_global = { "collision_log_render", _hs_type_boolean, collision_log_render_enable };
static struct hs_global_external collision_log_detailed_global = { "collision_log_detailed", _hs_type_boolean, collision_log_detailed };
static struct hs_global_external collision_log_extended_global = { "collision_log_extended", _hs_type_boolean, collision_log_extended };
static struct hs_global_external collision_log_totals_only_global = { "collision_log_totals_only", _hs_type_boolean, collision_log_totals_only };
static struct hs_global_external collision_log_time_global = { "collision_log_time", _hs_type_boolean, collision_log_time };
static struct hs_global_external profile_graph_global = { "profile_graph", _hs_type_boolean, profile_graph };
static struct hs_global_external profile_display_global = { "profile_display", _hs_type_boolean, profile_display };
static struct hs_global_external profile_timebase_ticks_global = { "profile_timebase_ticks", _hs_type_boolean, profile_timebase_ticks };
static struct hs_global_external profile_dump_frames_global = { "profile_dump_frames", _hs_type_boolean, profile_dump_frames };
static struct hs_global_external profile_dump_lost_frames_global = { "profile_dump_lost_frames", _hs_type_boolean, profile_dump_lost_frames };
static struct hs_global_external model_animation_compression_global = { "model_animation_compression", _hs_type_boolean, hs_model_animation_compression_enabled };
static struct hs_global_external model_animation_data_compressed_size_global = { "model_animation_data_compressed_size", _hs_type_long_integer, hs_model_animation_data_compressed_size };
static struct hs_global_external model_animation_data_uncompressed_size_global = { "model_animation_data_uncompressed_size", _hs_type_long_integer, hs_model_animation_data_uncompressed_size };
static struct hs_global_external model_animation_data_compression_savings_in_bytes_global = { "model_animation_data_compression_savings_in_bytes", _hs_type_long_integer, hs_model_animation_data_compression_savings_in_bytes };
static struct hs_global_external model_animation_data_compression_savings_in_bytes_at_import_global = { "model_animation_data_compression_savings_in_bytes_at_import", _hs_type_long_integer, hs_model_animation_data_compression_savings_in_bytes_at_import };
static struct hs_global_external model_animation_data_compression_savings_in_percent_global = { "model_animation_data_compression_savings_in_percent", _hs_type_real, hs_model_animation_data_compression_savings_in_percent };
static struct hs_global_external model_animation_bullshit0_global = { "model_animation_bullshit0", _hs_type_long_integer, hs_model_animation_bullshit };
static struct hs_global_external model_animation_bullshit1_global = { "model_animation_bullshit1", _hs_type_long_integer, (byte *)&hs_model_animation_bullshit + 0x4 };
static struct hs_global_external model_animation_bullshit2_global = { "model_animation_bullshit2", _hs_type_long_integer, (byte *)&hs_model_animation_bullshit + 0x8 };
static struct hs_global_external model_animation_bullshit3_global = { "model_animation_bullshit3", _hs_type_long_integer, (byte *)&hs_model_animation_bullshit + 0xc };
static struct hs_global_external debug_portals_global = { "debug_portals", _hs_type_boolean, debug_portals };
static struct hs_global_external debug_sprites_global = { "debug_sprites", _hs_type_boolean, debug_sprites };
static struct hs_global_external debug_inactive_objects_global = { "debug_inactive_objects", _hs_type_boolean, debug_inactive_objects };
static struct hs_global_external render_contrails_global = { "render_contrails", _hs_type_boolean, render_contrails_enabled };
static struct hs_global_external render_particles_global = { "render_particles", _hs_type_boolean, render_particles_enabled };
static struct hs_global_external render_psystems_global = { "render_psystems", _hs_type_boolean, render_particle_systems_enabled };
static struct hs_global_external render_wsystems_global = { "render_wsystems", _hs_type_boolean, render_weather_particle_systems_enabled };
static struct hs_global_external debug_objects_global = { "debug_objects", _hs_type_boolean, debug_objects };
static struct hs_global_external debug_objects_position_velocity_global = { "debug_objects_position_velocity", _hs_type_boolean, debug_objects_position_velocity };
static struct hs_global_external debug_objects_root_node_global = { "debug_objects_root_node", _hs_type_boolean, debug_objects_root_node };
static struct hs_global_external debug_objects_bounding_spheres_global = { "debug_objects_bounding_spheres", _hs_type_boolean, debug_objects_bounding_spheres };
static struct hs_global_external debug_objects_collision_models_global = { "debug_objects_collision_models", _hs_type_boolean, debug_objects_collision_models };
static struct hs_global_external debug_objects_physics_global = { "debug_objects_physics", _hs_type_boolean, debug_objects_physics };
static struct hs_global_external debug_objects_names_global = { "debug_objects_names", _hs_type_boolean, debug_objects_names };
static struct hs_global_external debug_objects_pathfinding_spheres_global = { "debug_objects_pathfinding_spheres", _hs_type_boolean, debug_objects_pathfinding_spheres };
static struct hs_global_external debug_objects_unit_vectors_global = { "debug_objects_unit_vectors", _hs_type_boolean, debug_objects_unit_vectors };
static struct hs_global_external debug_objects_unit_seats_global = { "debug_objects_unit_seats", _hs_type_boolean, debug_objects_unit_seats };
static struct hs_global_external debug_objects_unit_mouth_apeture_global = { "debug_objects_unit_mouth_apeture", _hs_type_boolean, debug_objects_unit_mouth_apeture };
static struct hs_global_external debug_objects_biped_physics_pills_global = { "debug_objects_biped_physics_pills", _hs_type_boolean, debug_objects_biped_physics_pills };
static struct hs_global_external debug_objects_biped_autoaim_pills_global = { "debug_objects_biped_autoaim_pills", _hs_type_boolean, debug_objects_biped_autoaim_pills };
static struct hs_global_external debug_objects_vehicle_powered_mass_points_global = { "debug_objects_vehicle_powered_mass_points", _hs_type_boolean, debug_objects_vehicle_powered_mass_points };
static struct hs_global_external debug_objects_devices_global = { "debug_objects_devices", _hs_type_boolean, debug_objects_devices };
static struct hs_global_external render_model_nodes_global = { "render_model_nodes", _hs_type_boolean, render_model_nodes };
static struct hs_global_external render_model_vertex_counts_global = { "render_model_vertex_counts", _hs_type_boolean, render_model_vertex_counts };
static struct hs_global_external render_model_index_counts_global = { "render_model_index_counts", _hs_type_boolean, render_model_index_counts };
static struct hs_global_external render_model_markers_global = { "render_model_markers", _hs_type_boolean, render_model_markers };
static struct hs_global_external render_model_no_geometry_global = { "render_model_no_geometry", _hs_type_boolean, render_model_no_geometry };
static struct hs_global_external render_shadows_global = { "render_shadows", _hs_type_boolean, render_shadows };
static struct hs_global_external debug_damage_global = { "debug_damage", _hs_type_boolean, debug_damage };
static struct hs_global_external debug_scripting_global = { "debug_scripting", _hs_type_boolean, debug_scripting };
static struct hs_global_external debug_trigger_volumes_global = { "debug_trigger_volumes", _hs_type_boolean, debug_trigger_volumes };
static struct hs_global_external debug_point_physics_global = { "debug_point_physics", _hs_type_boolean, debug_point_physics };
static struct hs_global_external debug_physics_disable_penetration_freeze_global = { "debug_physics_disable_penetration_freeze", _hs_type_boolean, debug_physics_disable_penetration_freeze };
static struct hs_global_external debug_motion_sensor_draw_all_units_global = { "debug_motion_sensor_draw_all_units", _hs_type_boolean, debug_motion_sensor_draw_all_units };
static struct hs_global_external collision_debug_global = { "collision_debug", _hs_type_boolean, collision_debug };
static struct hs_global_external collision_debug_spray_global = { "collision_debug_spray", _hs_type_boolean, collision_debug_spray };
static struct hs_global_external collision_debug_features_global = { "collision_debug_features", _hs_type_boolean, collision_debug_features };
static struct hs_global_external collision_debug_repeat_global = { "collision_debug_repeat", _hs_type_boolean, collision_debug_repeat };
static struct hs_global_external collision_debug_flag_front_facing_surfaces_global = { "collision_debug_flag_front_facing_surfaces", _hs_type_boolean, collision_debug_flag_front_facing_surfaces };
static struct hs_global_external collision_debug_flag_back_facing_surfaces_global = { "collision_debug_flag_back_facing_surfaces", _hs_type_boolean, collision_debug_flag_back_facing_surfaces };
static struct hs_global_external collision_debug_flag_ignore_two_sided_surfaces_global = { "collision_debug_flag_ignore_two_sided_surfaces", _hs_type_boolean, collision_debug_flag_ignore_two_sided_surfaces };
static struct hs_global_external collision_debug_flag_ignore_invisible_surfaces_global = { "collision_debug_flag_ignore_invisible_surfaces", _hs_type_boolean, collision_debug_flag_ignore_invisible_surfaces };
static struct hs_global_external collision_debug_flag_ignore_breakable_surfaces_global = { "collision_debug_flag_ignore_breakable_surfaces", _hs_type_boolean, collision_debug_flag_ignore_breakable_surfaces };
static struct hs_global_external collision_debug_flag_structure_global = { "collision_debug_flag_structure", _hs_type_boolean, collision_debug_flag_structure };
static struct hs_global_external collision_debug_flag_media_global = { "collision_debug_flag_media", _hs_type_boolean, collision_debug_flag_media };
static struct hs_global_external collision_debug_flag_objects_global = { "collision_debug_flag_objects", _hs_type_boolean, collision_debug_flag_objects };
static struct hs_global_external collision_debug_flag_objects_bipeds_global = { "collision_debug_flag_objects_bipeds", _hs_type_boolean, collision_debug_flag_objects_bipeds };
static struct hs_global_external collision_debug_flag_objects_vehicles_global = { "collision_debug_flag_objects_vehicles", _hs_type_boolean, collision_debug_flag_objects_vehicles };
static struct hs_global_external collision_debug_flag_objects_weapons_global = { "collision_debug_flag_objects_weapons", _hs_type_boolean, collision_debug_flag_objects_weapons };
static struct hs_global_external collision_debug_flag_objects_equipment_global = { "collision_debug_flag_objects_equipment", _hs_type_boolean, collision_debug_flag_objects_equipment };
static struct hs_global_external collision_debug_flag_objects_projectiles_global = { "collision_debug_flag_objects_projectiles", _hs_type_boolean, collision_debug_flag_objects_projectiles };
static struct hs_global_external collision_debug_flag_objects_scenery_global = { "collision_debug_flag_objects_scenery", _hs_type_boolean, collision_debug_flag_objects_scenery };
static struct hs_global_external collision_debug_flag_objects_machines_global = { "collision_debug_flag_objects_machines", _hs_type_boolean, collision_debug_flag_objects_machines };
static struct hs_global_external collision_debug_flag_objects_controls_global = { "collision_debug_flag_objects_controls", _hs_type_boolean, collision_debug_flag_objects_controls };
static struct hs_global_external collision_debug_flag_objects_light_fixtures_global = { "collision_debug_flag_objects_light_fixtures", _hs_type_boolean, collision_debug_flag_objects_light_fixtures };
static struct hs_global_external collision_debug_flag_objects_placeholders_global = { "collision_debug_flag_objects_placeholders", _hs_type_boolean, collision_debug_flag_objects_placeholders };
static struct hs_global_external collision_debug_flag_try_to_keep_location_valid_global = { "collision_debug_flag_try_to_keep_location_valid", _hs_type_boolean, collision_debug_flag_try_to_keep_location_valid };
static struct hs_global_external collision_debug_flag_skip_passthrough_bipeds_global = { "collision_debug_flag_skip_passthrough_bipeds", _hs_type_boolean, collision_debug_flag_skip_passthrough_bipeds };
static struct hs_global_external collision_debug_flag_use_vehicle_physics_global = { "collision_debug_flag_use_vehicle_physics", _hs_type_boolean, collision_debug_flag_use_vehicle_physics };
static struct hs_global_external collision_debug_point_x_global = { "collision_debug_point_x", _hs_type_real, collision_debug_point };
static struct hs_global_external collision_debug_point_y_global = { "collision_debug_point_y", _hs_type_real, (byte *)&collision_debug_point + 0x4 };
static struct hs_global_external collision_debug_point_z_global = { "collision_debug_point_z", _hs_type_real, (byte *)&collision_debug_point + 0x8 };
static struct hs_global_external collision_debug_vector_i_global = { "collision_debug_vector_i", _hs_type_real, collision_debug_vector };
static struct hs_global_external collision_debug_vector_j_global = { "collision_debug_vector_j", _hs_type_real, (byte *)&collision_debug_vector + 0x4 };
static struct hs_global_external collision_debug_vector_k_global = { "collision_debug_vector_k", _hs_type_real, (byte *)&collision_debug_vector + 0x8 };
static struct hs_global_external collision_debug_length_global = { "collision_debug_length", _hs_type_real, collision_debug_length };
static struct hs_global_external collision_debug_width_global = { "collision_debug_width", _hs_type_real, collision_debug_width };
static struct hs_global_external collision_debug_height_global = { "collision_debug_height", _hs_type_real, collision_debug_height };
static struct hs_global_external collision_debug_phantom_bsp_global = { "collision_debug_phantom_bsp", _hs_type_boolean, collision_debug_phantom_bsp };
static struct hs_global_external debug_obstacle_path_global = { "debug_obstacle_path", _hs_type_boolean, debug_obstacle_path };
static struct hs_global_external debug_obstacle_path_on_failure_global = { "debug_obstacle_path_on_failure", _hs_type_boolean, debug_obstacle_path_on_failure };
static struct hs_global_external debug_obstacle_path_start_point_x_global = { "debug_obstacle_path_start_point_x", _hs_type_real, debug_obstacle_path_start_point };
static struct hs_global_external debug_obstacle_path_start_point_y_global = { "debug_obstacle_path_start_point_y", _hs_type_real, (byte *)&debug_obstacle_path_start_point + 0x4 };
static struct hs_global_external debug_obstacle_path_start_surface_index_global = { "debug_obstacle_path_start_surface_index", _hs_type_long_integer, debug_obstacle_path_start_surface_index };
static struct hs_global_external debug_obstacle_path_goal_point_x_global = { "debug_obstacle_path_goal_point_x", _hs_type_real, debug_obstacle_path_goal_point };
static struct hs_global_external debug_obstacle_path_goal_point_y_global = { "debug_obstacle_path_goal_point_y", _hs_type_real, (byte *)&debug_obstacle_path_goal_point + 0x4 };
static struct hs_global_external debug_obstacle_path_goal_surface_index_global = { "debug_obstacle_path_goal_surface_index", _hs_type_long_integer, debug_obstacle_path_goal_surface_index };
static struct hs_global_external debug_camera_global = { "debug_camera", _hs_type_boolean, debug_camera };
static struct hs_global_external debug_player_global = { "debug_player", _hs_type_boolean, debug_player };
static struct hs_global_external debug_structure_global = { "debug_structure", _hs_type_boolean, debug_structure };
static struct hs_global_external debug_bsp_global = { "debug_bsp", _hs_type_boolean, debug_bsp };
static struct hs_global_external debug_input_global = { "debug_input", _hs_type_boolean, debug_input };
static struct hs_global_external debug_permanent_decals_global = { "debug_permanent_decals", _hs_type_boolean, debug_permanent_decals };
static struct hs_global_external debug_fog_planes_global = { "debug_fog_planes", _hs_type_boolean, debug_fog_planes };
static struct hs_global_external breakable_surfaces_global = { "breakable_surfaces", _hs_type_boolean, breakable_surface_effect_enabled };
static struct hs_global_external decals_global = { "decals", _hs_type_boolean, decals_enabled };
static struct hs_global_external debug_decals_global = { "debug_decals", _hs_type_boolean, debug_decals };
static struct hs_global_external debug_object_lights_global = { "debug_object_lights", _hs_type_boolean, debug_object_lights };
static struct hs_global_external debug_lights_global = { "debug_lights", _hs_type_boolean, debug_lights };
static struct hs_global_external debug_biped_physics_global = { "debug_biped_physics", _hs_type_boolean, debug_biped_physics };
static struct hs_global_external debug_biped_skip_update_global = { "debug_biped_skip_update", _hs_type_boolean, debug_biped_skip_update };
static struct hs_global_external debug_biped_skip_collision_global = { "debug_biped_skip_collision", _hs_type_boolean, debug_biped_skip_collision };
static struct hs_global_external debug_biped_limp_body_disable_global = { "debug_biped_limp_body_disable", _hs_type_boolean, debug_biped_limp_body_disable };
static struct hs_global_external debug_collision_skip_objects_global = { "debug_collision_skip_objects", _hs_type_boolean, debug_collision_skip_objects };
static struct hs_global_external debug_collision_skip_vectors_global = { "debug_collision_skip_vectors", _hs_type_boolean, debug_collision_skip_vectors };
static struct hs_global_external debug_material_effects_global = { "debug_material_effects", _hs_type_boolean, debug_material_effects };
static struct hs_global_external weather_global = { "weather", _hs_type_boolean, weather };
static struct hs_global_external ai_profile_disable_global = { "ai_profile_disable", _hs_type_boolean, ai_profile };
static struct hs_global_external ai_profile_random_global = { "ai_profile_random", _hs_type_boolean, (byte *)&ai_profile + 0x1 };
static struct hs_global_external ai_show_global = { "ai_show", _hs_type_boolean, (byte *)&ai_profile + 0x4 };
static struct hs_global_external ai_show_stats_global = { "ai_show_stats", _hs_type_boolean, (byte *)&ai_profile + 0x5 };
static struct hs_global_external ai_show_actors_global = { "ai_show_actors", _hs_type_boolean, (byte *)&ai_profile + 0x6 };
static struct hs_global_external ai_show_swarms_global = { "ai_show_swarms", _hs_type_boolean, (byte *)&ai_profile + 0x7 };
static struct hs_global_external ai_show_paths_global = { "ai_show_paths", _hs_type_boolean, (byte *)&ai_profile + 0x8 };
static struct hs_global_external ai_show_line_of_sight_global = { "ai_show_line_of_sight", _hs_type_boolean, (byte *)&ai_profile + 0x9 };
static struct hs_global_external ai_show_prop_types_global = { "ai_show_prop_types", _hs_type_boolean, (byte *)&ai_profile + 0xa };
static struct hs_global_external ai_show_sound_distance_global = { "ai_show_sound_distance", _hs_type_boolean, (byte *)&ai_profile + 0xb };
static struct hs_global_external ai_render_global = { "ai_render", _hs_type_boolean, (byte *)&ai_debug + 0xa5 };
static struct hs_global_external ai_render_all_actors_global = { "ai_render_all_actors", _hs_type_boolean, (byte *)&ai_debug + 0xa6 };
static struct hs_global_external ai_render_inactive_actors_global = { "ai_render_inactive_actors", _hs_type_boolean, (byte *)&ai_debug + 0xa7 };
static struct hs_global_external ai_render_lineoffire_crouching_global = { "ai_render_lineoffire_crouching", _hs_type_boolean, (byte *)&ai_debug + 0xa8 };
static struct hs_global_external ai_render_lineoffire_global = { "ai_render_lineoffire", _hs_type_boolean, (byte *)&ai_debug + 0xa9 };
static struct hs_global_external ai_render_lineofsight_global = { "ai_render_lineofsight", _hs_type_boolean, (byte *)&ai_debug + 0xaa };
static struct hs_global_external ai_render_ballistic_lineoffire_global = { "ai_render_ballistic_lineoffire", _hs_type_boolean, (byte *)&ai_debug + 0xab };
static struct hs_global_external ai_render_encounter_activeregion_global = { "ai_render_encounter_activeregion", _hs_type_boolean, (byte *)&ai_debug + 0xac };
static struct hs_global_external ai_render_vision_cones_global = { "ai_render_vision_cones", _hs_type_boolean, (byte *)&ai_debug + 0xad };
static struct hs_global_external ai_render_current_state_global = { "ai_render_current_state", _hs_type_boolean, (byte *)&ai_debug + 0xae };
static struct hs_global_external ai_render_detailed_state_global = { "ai_render_detailed_state", _hs_type_boolean, (byte *)&ai_debug + 0xaf };
static struct hs_global_external ai_render_props_global = { "ai_render_props", _hs_type_boolean, (byte *)&ai_debug + 0xb0 };
static struct hs_global_external ai_render_props_web_global = { "ai_render_props_web", _hs_type_boolean, (byte *)&ai_debug + 0xb1 };
static struct hs_global_external ai_render_props_no_friends_global = { "ai_render_props_no_friends", _hs_type_boolean, (byte *)&ai_debug + 0xb2 };
static struct hs_global_external ai_render_props_unreachable_global = { "ai_render_props_unreachable", _hs_type_boolean, (byte *)&ai_debug + 0xb4 };
static struct hs_global_external ai_render_props_unopposable_global = { "ai_render_props_unopposable", _hs_type_boolean, (byte *)&ai_debug + 0xb5 };
static struct hs_global_external ai_render_props_target_weight_global = { "ai_render_props_target_weight", _hs_type_boolean, (byte *)&ai_debug + 0xb3 };
static struct hs_global_external ai_render_idle_look_global = { "ai_render_idle_look", _hs_type_boolean, (byte *)&ai_debug + 0xb6 };
static struct hs_global_external ai_render_support_surfaces_global = { "ai_render_support_surfaces", _hs_type_boolean, (byte *)&ai_debug + 0xba };
static struct hs_global_external ai_render_recent_damage_global = { "ai_render_recent_damage", _hs_type_boolean, (byte *)&ai_debug + 0xbb };
static struct hs_global_external ai_render_threats_global = { "ai_render_threats", _hs_type_boolean, (byte *)&ai_debug + 0xbc };
static struct hs_global_external ai_render_emotions_global = { "ai_render_emotions", _hs_type_boolean, (byte *)&ai_debug + 0xbd };
static struct hs_global_external ai_render_audibility_global = { "ai_render_audibility", _hs_type_boolean, (byte *)&ai_debug + 0xbe };
static struct hs_global_external ai_render_aiming_vectors_global = { "ai_render_aiming_vectors", _hs_type_boolean, (byte *)&ai_debug + 0xbf };
static struct hs_global_external ai_render_secondary_looking_global = { "ai_render_secondary_looking", _hs_type_boolean, (byte *)&ai_debug + 0xc0 };
static struct hs_global_external ai_render_targets_global = { "ai_render_targets", _hs_type_boolean, (byte *)&ai_debug + 0xb7 };
static struct hs_global_external ai_render_targets_last_visible_global = { "ai_render_targets_last_visible", _hs_type_boolean, (byte *)&ai_debug + 0xb8 };
static struct hs_global_external ai_render_states_global = { "ai_render_states", _hs_type_boolean, (byte *)&ai_debug + 0xb9 };
static struct hs_global_external ai_render_vitality_global = { "ai_render_vitality", _hs_type_boolean, (byte *)&ai_debug + 0xc1 };
static struct hs_global_external ai_render_active_cover_seeking_global = { "ai_render_active_cover_seeking", _hs_type_boolean, (byte *)&ai_debug + 0xc2 };
static struct hs_global_external ai_render_evaluations_global = { "ai_render_evaluations", _hs_type_boolean, (byte *)&ai_debug + 0xc3 };
static struct hs_global_external ai_render_pursuit_global = { "ai_render_pursuit", _hs_type_boolean, (byte *)&ai_debug + 0xc4 };
static struct hs_global_external ai_render_shooting_global = { "ai_render_shooting", _hs_type_boolean, (byte *)&ai_debug + 0xc5 };
static struct hs_global_external ai_render_trigger_global = { "ai_render_trigger", _hs_type_boolean, (byte *)&ai_debug + 0xc6 };
static struct hs_global_external ai_render_projectile_aiming_global = { "ai_render_projectile_aiming", _hs_type_boolean, (byte *)&ai_debug + 0xc7 };
static struct hs_global_external ai_render_aiming_validity_global = { "ai_render_aiming_validity", _hs_type_boolean, (byte *)&ai_debug + 0xc8 };
static struct hs_global_external ai_render_speech_global = { "ai_render_speech", _hs_type_boolean, (byte *)&ai_debug + 0xc9 };
static struct hs_global_external ai_render_teams_global = { "ai_render_teams", _hs_type_boolean, (byte *)&ai_debug + 0xca };
static struct hs_global_external ai_render_player_ratings_global = { "ai_render_player_ratings", _hs_type_boolean, (byte *)&ai_debug + 0xcb };
static struct hs_global_external ai_render_spatial_effects_global = { "ai_render_spatial_effects", _hs_type_boolean, (byte *)&ai_debug + 0xcc };
static struct hs_global_external ai_render_firing_positions_global = { "ai_render_firing_positions", _hs_type_boolean, (byte *)&ai_debug + 0xcd };
static struct hs_global_external ai_render_gun_positions_global = { "ai_render_gun_positions", _hs_type_boolean, (byte *)&ai_debug + 0xce };
static struct hs_global_external ai_render_burst_geometry_global = { "ai_render_burst_geometry", _hs_type_boolean, (byte *)&ai_debug + 0xcf };
static struct hs_global_external ai_render_vehicle_avoidance_global = { "ai_render_vehicle_avoidance", _hs_type_boolean, (byte *)&ai_debug + 0xd0 };
static struct hs_global_external ai_render_vehicles_enterable_global = { "ai_render_vehicles_enterable", _hs_type_boolean, (byte *)&ai_debug + 0xd1 };
static struct hs_global_external ai_render_melee_check_global = { "ai_render_melee_check", _hs_type_boolean, (byte *)&ai_debug + 0xd2 };
static struct hs_global_external ai_render_dialogue_variants_global = { "ai_render_dialogue_variants", _hs_type_boolean, (byte *)&ai_debug + 0xd3 };
static struct hs_global_external ai_render_grenade_decisions_global = { "ai_render_grenade_decisions", _hs_type_boolean, (byte *)&ai_debug + 0xd4 };
static struct hs_global_external ai_render_danger_zones_global = { "ai_render_danger_zones", _hs_type_boolean, (byte *)&ai_debug + 0xd5 };
static struct hs_global_external ai_render_charge_decisions_global = { "ai_render_charge_decisions", _hs_type_boolean, (byte *)&ai_debug + 0xd6 };
static struct hs_global_external ai_render_control_global = { "ai_render_control", _hs_type_boolean, (byte *)&ai_debug + 0xd7 };
static struct hs_global_external ai_render_activation_global = { "ai_render_activation", _hs_type_boolean, (byte *)&ai_debug + 0xd8 };
static struct hs_global_external ai_render_paths_global = { "ai_render_paths", _hs_type_boolean, (byte *)&ai_debug + 0xd9 };
static struct hs_global_external ai_render_paths_selected_only_global = { "ai_render_paths_selected_only", _hs_type_boolean, (byte *)&ai_debug + 0xda };
static struct hs_global_external ai_render_paths_destination_global = { "ai_render_paths_destination", _hs_type_boolean, (byte *)&ai_debug + 0xe4 };
static struct hs_global_external ai_render_paths_raw_global = { "ai_render_paths_raw", _hs_type_boolean, (byte *)&ai_debug + 0xdd };
static struct hs_global_external ai_render_paths_current_global = { "ai_render_paths_current", _hs_type_boolean, (byte *)&ai_debug + 0xdc };
static struct hs_global_external ai_render_paths_failed_global = { "ai_render_paths_failed", _hs_type_boolean, (byte *)&ai_debug + 0xdb };
static struct hs_global_external ai_render_paths_smoothed_global = { "ai_render_paths_smoothed", _hs_type_boolean, (byte *)&ai_debug + 0xde };
static struct hs_global_external ai_render_paths_avoided_global = { "ai_render_paths_avoided", _hs_type_boolean, (byte *)&ai_debug + 0xdf };
static struct hs_global_external ai_render_paths_avoidance_segment_global = { "ai_render_paths_avoidance_segment", _hs_type_short_integer, (byte *)&ai_debug + 0xe0 };
static struct hs_global_external ai_render_paths_avoidance_obstacles_global = { "ai_render_paths_avoidance_obstacles", _hs_type_boolean, (byte *)&ai_debug + 0xe2 };
static struct hs_global_external ai_render_paths_avoidance_search_global = { "ai_render_paths_avoidance_search", _hs_type_boolean, (byte *)&ai_debug + 0xe3 };
static struct hs_global_external ai_render_paths_nodes_global = { "ai_render_paths_nodes", _hs_type_boolean, (byte *)&ai_debug + 0xe5 };
static struct hs_global_external ai_render_paths_nodes_all_global = { "ai_render_paths_nodes_all", _hs_type_boolean, (byte *)&ai_debug + 0xe6 };
static struct hs_global_external ai_render_paths_nodes_polygons_global = { "ai_render_paths_nodes_polygons", _hs_type_boolean, (byte *)&ai_debug + 0xe7 };
static struct hs_global_external ai_render_paths_nodes_costs_global = { "ai_render_paths_nodes_costs", _hs_type_boolean, (byte *)&ai_debug + 0xe8 };
static struct hs_global_external ai_render_paths_nodes_closest_global = { "ai_render_paths_nodes_closest", _hs_type_boolean, (byte *)&ai_debug + 0xe9 };
static struct hs_global_external ai_render_player_aiming_blocked_global = { "ai_render_player_aiming_blocked", _hs_type_boolean, (byte *)&ai_debug + 0xea };
static struct hs_global_external ai_render_vector_avoidance_global = { "ai_render_vector_avoidance", _hs_type_boolean, (byte *)&ai_debug + 0xeb };
static struct hs_global_external ai_render_vector_avoidance_rays_global = { "ai_render_vector_avoidance_rays", _hs_type_boolean, (byte *)&ai_debug + 0xec };
static struct hs_global_external ai_render_vector_avoidance_sense_t_global = { "ai_render_vector_avoidance_sense_t", _hs_type_boolean, (byte *)&ai_debug + 0xed };
static struct hs_global_external ai_render_vector_avoidance_avoid_t_global = { "ai_render_vector_avoidance_avoid_t", _hs_type_boolean, (byte *)&ai_debug + 0xee };
static struct hs_global_external ai_render_vector_avoidance_clear_time_global = { "ai_render_vector_avoidance_clear_time", _hs_type_boolean, (byte *)&ai_debug + 0xef };
static struct hs_global_external ai_render_vector_avoidance_weights_global = { "ai_render_vector_avoidance_weights", _hs_type_boolean, (byte *)&ai_debug + 0xf0 };
static struct hs_global_external ai_render_vector_avoidance_objects_global = { "ai_render_vector_avoidance_objects", _hs_type_boolean, (byte *)&ai_debug + 0xf1 };
static struct hs_global_external ai_render_vector_avoidance_intermediate_global = { "ai_render_vector_avoidance_intermediate", _hs_type_boolean, (byte *)&ai_debug + 0xf2 };
static struct hs_global_external ai_render_postcombat_global = { "ai_render_postcombat", _hs_type_boolean, (byte *)&ai_debug + 0xf3 };
static struct hs_global_external ai_print_pursuit_checks_global = { "ai_print_pursuit_checks", _hs_type_boolean, (byte *)&ai_debug + 0x8a };
static struct hs_global_external ai_print_rules_global = { "ai_print_rules", _hs_type_boolean, (byte *)&ai_debug + 0x8b };
static struct hs_global_external ai_print_rule_values_global = { "ai_print_rule_values", _hs_type_boolean, (byte *)&ai_debug + 0x8c };
static struct hs_global_external ai_print_major_upgrade_global = { "ai_print_major_upgrade", _hs_type_boolean, (byte *)&ai_debug + 0x89 };
static struct hs_global_external ai_print_respawn_global = { "ai_print_respawn", _hs_type_boolean, (byte *)&ai_debug + 0x8d };
static struct hs_global_external ai_print_evaluation_statistics_global = { "ai_print_evaluation_statistics", _hs_type_boolean, (byte *)&ai_debug + 0x8e };
static struct hs_global_external ai_print_communication_global = { "ai_print_communication", _hs_type_boolean, (byte *)&ai_debug + 0x8f };
static struct hs_global_external ai_print_communication_player_global = { "ai_print_communication_player", _hs_type_boolean, (byte *)&ai_debug + 0x90 };
static struct hs_global_external ai_print_vocalizations_global = { "ai_print_vocalizations", _hs_type_boolean, (byte *)&ai_debug + 0x91 };
static struct hs_global_external ai_print_placement_global = { "ai_print_placement", _hs_type_boolean, (byte *)&ai_debug + 0x92 };
static struct hs_global_external ai_print_speech_global = { "ai_print_speech", _hs_type_boolean, (byte *)&ai_debug + 0x93 };
static struct hs_global_external ai_print_speech_timers_global = { "ai_print_speech_timers", _hs_type_boolean, (byte *)&ai_debug + 0x94 };
static struct hs_global_external ai_print_allegiance_global = { "ai_print_allegiance", _hs_type_boolean, (byte *)&ai_debug + 0x95 };
static struct hs_global_external ai_print_lost_speech_global = { "ai_print_lost_speech", _hs_type_boolean, (byte *)&ai_debug + 0x96 };
static struct hs_global_external ai_print_migration_global = { "ai_print_migration", _hs_type_boolean, (byte *)&ai_debug + 0x97 };
static struct hs_global_external ai_print_automatic_migration_global = { "ai_print_automatic_migration", _hs_type_boolean, (byte *)&ai_debug + 0x98 };
static struct hs_global_external ai_print_scripting_global = { "ai_print_scripting", _hs_type_boolean, (byte *)&ai_debug + 0x99 };
static struct hs_global_external ai_print_surprise_global = { "ai_print_surprise", _hs_type_boolean, (byte *)&ai_debug + 0x9a };
static struct hs_global_external ai_print_command_lists_global = { "ai_print_command_lists", _hs_type_boolean, (byte *)&ai_debug + 0x9b };
static struct hs_global_external ai_print_damage_modifiers_global = { "ai_print_damage_modifiers", _hs_type_boolean, (byte *)&ai_debug + 0x9c };
static struct hs_global_external ai_print_secondary_looking_global = { "ai_print_secondary_looking", _hs_type_boolean, (byte *)&ai_debug + 0x9d };
static struct hs_global_external ai_print_oversteer_global = { "ai_print_oversteer", _hs_type_boolean, (byte *)&ai_debug + 0x9e };
static struct hs_global_external ai_print_conversations_global = { "ai_print_conversations", _hs_type_boolean, (byte *)&ai_debug + 0x9f };
static struct hs_global_external ai_print_killing_sprees_global = { "ai_print_killing_sprees", _hs_type_boolean, (byte *)&ai_debug + 0xa0 };
static struct hs_global_external ai_print_acknowledgement_global = { "ai_print_acknowledgement", _hs_type_boolean, (byte *)&ai_debug + 0xa1 };
static struct hs_global_external ai_print_unfinished_paths_global = { "ai_print_unfinished_paths", _hs_type_boolean, (byte *)&ai_debug + 0xa2 };
static struct hs_global_external ai_print_bsp_transition_global = { "ai_print_bsp_transition", _hs_type_boolean, (byte *)&ai_debug + 0xa3 };
static struct hs_global_external ai_print_uncovering_global = { "ai_print_uncovering", _hs_type_boolean, (byte *)&ai_debug + 0xa4 };
static struct hs_global_external ai_debug_fast_los_global = { "ai_debug_fast_los", _hs_type_boolean, (byte *)&ai_debug + 0x4 };
static struct hs_global_external ai_debug_oversteer_disable_global = { "ai_debug_oversteer_disable", _hs_type_boolean, (byte *)&ai_debug + 0x11 };
static struct hs_global_external ai_debug_evaluate_all_positions_global = { "ai_debug_evaluate_all_positions", _hs_type_boolean, (byte *)&ai_debug + 0x5 };
static struct hs_global_external ai_debug_path_global = { "ai_debug_path", _hs_type_boolean, (byte *)&ai_debug + 0x3c };
static struct hs_global_external ai_debug_path_start_freeze_global = { "ai_debug_path_start_freeze", _hs_type_boolean, (byte *)&ai_debug + 0x3d };
static struct hs_global_external ai_debug_path_end_freeze_global = { "ai_debug_path_end_freeze", _hs_type_boolean, (byte *)&ai_debug + 0x3e };
static struct hs_global_external ai_debug_path_flood_global = { "ai_debug_path_flood", _hs_type_boolean, (byte *)&ai_debug + 0x3f };
static struct hs_global_external ai_debug_path_maximum_radius_global = { "ai_debug_path_maximum_radius", _hs_type_real, (byte *)&ai_debug + 0x40 };
static struct hs_global_external ai_debug_path_attractor_global = { "ai_debug_path_attractor", _hs_type_boolean, (byte *)&ai_debug + 0x44 };
static struct hs_global_external ai_debug_path_attractor_radius_global = { "ai_debug_path_attractor_radius", _hs_type_real, (byte *)&ai_debug + 0x48 };
static struct hs_global_external ai_debug_path_attractor_weight_global = { "ai_debug_path_attractor_weight", _hs_type_real, (byte *)&ai_debug + 0x4c };
static struct hs_global_external ai_debug_path_accept_radius_global = { "ai_debug_path_accept_radius", _hs_type_real, (byte *)&ai_debug + 0x50 };
static struct hs_global_external ai_debug_ballistic_lineoffire_freeze_global = { "ai_debug_ballistic_lineoffire_freeze", _hs_type_boolean, (byte *)&ai_debug + 0x88 };
static struct hs_global_external ai_debug_communication_random_disabled_global = { "ai_debug_communication_random_disabled", _hs_type_boolean, (byte *)&ai_debug + 0x85 };
static struct hs_global_external ai_debug_communication_timeout_disabled_global = { "ai_debug_communication_timeout_disabled", _hs_type_boolean, (byte *)&ai_debug + 0x86 };
static struct hs_global_external ai_debug_communication_unit_repeat_disabled_global = { "ai_debug_communication_unit_repeat_disabled", _hs_type_boolean, (byte *)&ai_debug + 0x87 };
static struct hs_global_external ai_debug_communication_focus_enable_global = { "ai_debug_communication_focus_enable", _hs_type_boolean, (byte *)&ai_debug + 0x84 };
static struct hs_global_external ai_debug_blind_global = { "ai_debug_blind", _hs_type_boolean, (byte *)&ai_debug + 0xb };
static struct hs_global_external ai_debug_deaf_global = { "ai_debug_deaf", _hs_type_boolean, (byte *)&ai_debug + 0xc };
static struct hs_global_external ai_debug_invisible_player_global = { "ai_debug_invisible_player", _hs_type_boolean, (byte *)&ai_debug + 0x7 };
static struct hs_global_external ai_debug_ignore_player_global = { "ai_debug_ignore_player", _hs_type_boolean, (byte *)&ai_debug + 0x6 };
static struct hs_global_external ai_debug_flee_always_global = { "ai_debug_flee_always", _hs_type_boolean, (byte *)&ai_debug + 0x8 };
static struct hs_global_external ai_debug_force_all_active_global = { "ai_debug_force_all_active", _hs_type_boolean, (byte *)&ai_debug + 0x9 };
static struct hs_global_external ai_debug_disable_wounded_sounds_global = { "ai_debug_disable_wounded_sounds", _hs_type_boolean, (byte *)&ai_debug + 0xa };
static struct hs_global_external ai_debug_force_vocalizations_global = { "ai_debug_force_vocalizations", _hs_type_boolean, (byte *)&ai_debug + 0xd };
static struct hs_global_external ai_debug_force_crouch_global = { "ai_debug_force_crouch", _hs_type_boolean, (byte *)&ai_debug + 0xe };
static struct hs_global_external ai_debug_path_disable_smoothing_global = { "ai_debug_path_disable_smoothing", _hs_type_boolean, (byte *)&ai_debug + 0x10 };
static struct hs_global_external ai_debug_path_disable_obstacle_avoidance_global = { "ai_debug_path_disable_obstacle_avoidance", _hs_type_boolean, (byte *)&ai_debug + 0xf };
static struct hs_global_external ai_fix_defending_guard_firing_positions_global = { "ai_fix_defending_guard_firing_positions", _hs_type_boolean, (byte *)&ai_debug + 0x2 };
static struct hs_global_external ai_fix_actor_variants_global = { "ai_fix_actor_variants", _hs_type_boolean, (byte *)&ai_debug + 0x3 };
static struct hs_global_external controls_enable_crouch_global = { "controls_enable_crouch", _hs_type_boolean, controls_enable_crouch };
static struct hs_global_external controls_swapped_global = { "controls_swapped", _hs_type_boolean, controls_swapped };
static struct hs_global_external controls_enable_doubled_spin_global = { "controls_enable_doubled_spin", _hs_type_boolean, controls_enable_doubled_spin };
static struct hs_global_external controls_swap_doubled_spin_state_global = { "controls_swap_doubled_spin_state", _hs_type_boolean, controls_swap_doubled_spin_state };
static struct hs_global_external player0_look_yaw_rate_global = { "player0_look_yaw_rate", _hs_type_real, player_look_yaw_rate };
static struct hs_global_external player1_look_yaw_rate_global = { "player1_look_yaw_rate", _hs_type_real, (byte *)&player_look_yaw_rate + 0x4 };
static struct hs_global_external player2_look_yaw_rate_global = { "player2_look_yaw_rate", _hs_type_real, (byte *)&player_look_yaw_rate + 0x8 };
static struct hs_global_external player3_look_yaw_rate_global = { "player3_look_yaw_rate", _hs_type_real, (byte *)&player_look_yaw_rate + 0xc };
static struct hs_global_external player0_look_pitch_rate_global = { "player0_look_pitch_rate", _hs_type_real, player_look_pitch_rate };
static struct hs_global_external player1_look_pitch_rate_global = { "player1_look_pitch_rate", _hs_type_real, (byte *)&player_look_pitch_rate + 0x4 };
static struct hs_global_external player2_look_pitch_rate_global = { "player2_look_pitch_rate", _hs_type_real, (byte *)&player_look_pitch_rate + 0x8 };
static struct hs_global_external player3_look_pitch_rate_global = { "player3_look_pitch_rate", _hs_type_real, (byte *)&player_look_pitch_rate + 0xc };
static struct hs_global_external player_autoaim_global = { "player_autoaim", _hs_type_boolean, player_autoaim_flag };
static struct hs_global_external player_magnetism_global = { "player_magnetism", _hs_type_boolean, player_magnetism_flag };
static struct hs_global_external debug_player_teleport_global = { "debug_player_teleport", _hs_type_boolean, debug_render_player_teleport };
static struct hs_global_external texture_cache_graph_global = { "texture_cache_graph", _hs_type_boolean, texture_cache_debug_options };
static struct hs_global_external texture_cache_list_global = { "texture_cache_list", _hs_type_boolean, (byte *)&texture_cache_debug_options + 0x1 };
static struct hs_global_external director_camera_switch_fast_global = { "director_camera_switch_fast", _hs_type_boolean, director_camera_switch_fast };
static struct hs_global_external debug_recording_global = { "debug_recording", _hs_type_boolean, debug_recording };
static struct hs_global_external debug_recording_newlines_global = { "debug_recording_newlines", _hs_type_short_integer, debug_recording_newlines };
static struct hs_global_external debug_player_color_global = { "debug_player_color", _hs_type_short_integer, debug_player_color };
static struct hs_global_external find_all_fucked_up_shit_global = { "find_all_fucked_up_shit", _hs_type_boolean, find_all_fucked_up_shit };
static struct hs_global_external allow_out_of_sync_global = { "allow_out_of_sync", _hs_type_boolean, allow_out_of_sync };
static struct hs_global_external global_connection_dont_timeout_global = { "global_connection_dont_timeout", _hs_type_boolean, global_connection_dont_timeout };
static struct hs_global_external run_game_scripts_global = { "run_game_scripts", _hs_type_boolean, NULL };

struct hs_global_external *hs_external_globals[] =
{
	&rasterizer_near_clip_distance_global,
	&rasterizer_far_clip_distance_global,
	&rasterizer_first_person_weapon_near_clip_distance_global,
	&rasterizer_first_person_weapon_far_clip_distance_global,
	&rasterizer_pushbuffer_size_global,
	&rasterizer_pushbuffer_kickoff_size_global,
	&rasterizer_floating_point_zbuffer_global,
	&rasterizer_framerate_throttle_global,
	&rasterizer_framerate_stabilization_global,
	&rasterizer_refresh_rate_global,
	&rasterizer_frame_bounds_left_global,
	&rasterizer_frame_bounds_right_global,
	&rasterizer_frame_bounds_top_global,
	&rasterizer_frame_bounds_bottom_global,
	&rasterizer_stats_global,
	&rasterizer_mode_global,
	&rasterizer_wireframe_global,
	&rasterizer_smart_global,
	&rasterizer_debug_model_vertices_global,
	&rasterizer_debug_model_lod_global,
	&rasterizer_debug_transparents_global,
	&rasterizer_debug_meter_shader_global,
	&rasterizer_models_global,
	&rasterizer_model_transparents_global,
	&rasterizer_draw_first_person_weapon_first_global,
	&rasterizer_stencil_mask_global,
	&rasterizer_environment_global,
	&rasterizer_environment_lightmaps_global,
	&rasterizer_environment_shadows_global,
	&rasterizer_environment_diffuse_lights_global,
	&rasterizer_environment_diffuse_textures_global,
	&rasterizer_environment_decals_global,
	&rasterizer_environment_specular_lights_global,
	&rasterizer_environment_specular_lightmaps_global,
	&rasterizer_environment_reflection_lightmap_mask_global,
	&rasterizer_environment_reflection_mirrors_global,
	&rasterizer_environment_reflections_global,
	&rasterizer_environment_transparents_global,
	&rasterizer_environment_fog_global,
	&rasterizer_environment_fog_screen_global,
	&rasterizer_water_global,
	&rasterizer_lens_flares_global,
	&rasterizer_dynamic_unlit_geometry_global,
	&rasterizer_dynamic_lit_geometry_global,
	&rasterizer_dynamic_screen_geometry_global,
	&rasterizer_hud_motion_sensor_global,
	&rasterizer_detail_objects_global,
	&rasterizer_debug_geometry_global,
	&rasterizer_debug_geometry_multipass_global,
	&rasterizer_fog_atmosphere_global,
	&rasterizer_fog_plane_global,
	&rasterizer_bump_mapping_global,
	&rasterizer_lightmap_ambient_global,
	&rasterizer_lightmap_mode_global,
	&rasterizer_lightmaps_incident_radiosity_global,
	&rasterizer_lightmaps_filtering_global,
	&rasterizer_model_lighting_ambient_global,
	&rasterizer_environment_alpha_testing_global,
	&rasterizer_environment_specular_mask_global,
	&rasterizer_shadows_convolution_global,
	&rasterizer_shadows_debug_global,
	&rasterizer_water_mipmapping_global,
	&rasterizer_active_camouflage_global,
	&rasterizer_active_camouflage_multipass_global,
	&rasterizer_plasma_energy_global,
	&rasterizer_lens_flares_occlusion_global,
	&rasterizer_lens_flares_occlusion_debug_global,
	&rasterizer_ray_of_buddha_global,
	&rasterizer_screen_flashes_global,
	&rasterizer_screen_effects_global,
	&rasterizer_DXTC_noise_global,
	&rasterizer_soft_filter_global,
	&rasterizer_secondary_render_target_debug_global,
	&rasterizer_profile_log_global,
	&rasterizer_detail_objects_offset_multiplier_global,
	&rasterizer_zbias_global,
	&rasterizer_zoffset_global,
	&force_all_player_views_to_default_player_global,
	&rasterizer_safe_frame_bounds_global,
	&freeze_flying_camera_global,
	&rasterizer_zsprites_global,
	&rasterizer_filthy_decal_fog_hack_global,
	&rasterizer_splitscreen_VB_optimization_global,
	&rasterizer_profile_print_locks_global,
	&rasterizer_profile_objectlock_time_global,
	&pad3_global,
	&pad3_scale_global,
	&f0_global,
	&f1_global,
	&f2_global,
	&f3_global,
	&f4_global,
	&f5_global,
	&rasterizer_transparent_pixel_counter_global,
	&debug_no_frustum_clip_global,
	&debug_frustum_global,
	&debug_bink_global,
	&screenshot_size_global,
	&screenshot_count_global,
	&terminal_render_global,
	&console_dump_to_file_global,
	&player_spawn_count_global,
	&debug_object_garbage_collection_global,
	&debug_render_freeze_global,
	&debug_no_drawing_global,
	&debug_input_target_global,
	&temporary_hud_global,
	&debug_leaf_index_global,
	&debug_leaf_portal_index_global,
	&debug_leaf_portals_global,
	&debug_unit_all_animations_global,
	&debug_unit_animations_global,
	&debug_unit_illumination_global,
	&debug_damage_taken_global,
	&cheat_deathless_player_global,
	&cheat_jetpack_global,
	&cheat_infinite_ammo_global,
	&cheat_bottomless_clip_global,
	&cheat_bump_possession_global,
	&cheat_super_jump_global,
	&cheat_reflexive_damage_effects_global,
	&cheat_medusa_global,
	&cheat_omnipotent_global,
	&cheat_controller_global,
	&effects_corpse_nonviolent_global,
	&debug_effects_nonviolent_global,
	&debug_sound_cache_global,
	&debug_sound_global,
	&debug_looping_sound_global,
	&debug_sound_channels_global,
	&loud_dialog_hack_global,
	&sound_gain_under_dialog_global,
	&debug_sound_environment_global,
	&object_light_ambient_base_global,
	&object_light_ambient_scale_global,
	&object_light_secondary_scale_global,
	&object_light_interpolate_global,
	&model_animation_compression_global,
	&model_animation_data_compressed_size_global,
	&model_animation_data_uncompressed_size_global,
	&model_animation_data_compression_savings_in_bytes_global,
	&model_animation_data_compression_savings_in_bytes_at_import_global,
	&model_animation_data_compression_savings_in_percent_global,
	&model_animation_bullshit0_global,
	&model_animation_bullshit1_global,
	&model_animation_bullshit2_global,
	&model_animation_bullshit3_global,
	&rider_ejection_global,
	&stun_enable_global,
	&debug_sprites_global,
	&debug_portals_global,
	&debug_inactive_objects_global,
	&render_contrails_global,
	&render_particles_global,
	&render_psystems_global,
	&render_wsystems_global,
	&debug_objects_global,
	&debug_objects_position_velocity_global,
	&debug_objects_root_node_global,
	&debug_objects_bounding_spheres_global,
	&debug_objects_collision_models_global,
	&debug_objects_physics_global,
	&debug_objects_names_global,
	&debug_objects_pathfinding_spheres_global,
	&debug_objects_unit_vectors_global,
	&debug_objects_unit_seats_global,
	&debug_objects_unit_mouth_apeture_global,
	&debug_objects_biped_physics_pills_global,
	&debug_objects_biped_autoaim_pills_global,
	&debug_objects_vehicle_powered_mass_points_global,
	&debug_objects_devices_global,
	&render_model_nodes_global,
	&render_model_vertex_counts_global,
	&render_model_index_counts_global,
	&render_model_markers_global,
	&render_model_no_geometry_global,
	&render_shadows_global,
	&debug_damage_global,
	&debug_scripting_global,
	&debug_trigger_volumes_global,
	&debug_point_physics_global,
	&debug_physics_disable_penetration_freeze_global,
	&debug_motion_sensor_draw_all_units_global,
	&collision_debug_global,
	&collision_debug_spray_global,
	&collision_debug_features_global,
	&collision_debug_repeat_global,
	&collision_debug_flag_front_facing_surfaces_global,
	&collision_debug_flag_back_facing_surfaces_global,
	&collision_debug_flag_ignore_two_sided_surfaces_global,
	&collision_debug_flag_ignore_invisible_surfaces_global,
	&collision_debug_flag_ignore_breakable_surfaces_global,
	&collision_debug_flag_structure_global,
	&collision_debug_flag_media_global,
	&collision_debug_flag_objects_global,
	&collision_debug_flag_objects_bipeds_global,
	&collision_debug_flag_objects_vehicles_global,
	&collision_debug_flag_objects_weapons_global,
	&collision_debug_flag_objects_equipment_global,
	&collision_debug_flag_objects_projectiles_global,
	&collision_debug_flag_objects_scenery_global,
	&collision_debug_flag_objects_machines_global,
	&collision_debug_flag_objects_controls_global,
	&collision_debug_flag_objects_light_fixtures_global,
	&collision_debug_flag_objects_placeholders_global,
	&collision_debug_flag_try_to_keep_location_valid_global,
	&collision_debug_flag_skip_passthrough_bipeds_global,
	&collision_debug_flag_use_vehicle_physics_global,
	&collision_debug_point_x_global,
	&collision_debug_point_y_global,
	&collision_debug_point_z_global,
	&collision_debug_vector_i_global,
	&collision_debug_vector_j_global,
	&collision_debug_vector_k_global,
	&collision_debug_length_global,
	&collision_debug_width_global,
	&collision_debug_height_global,
	&collision_debug_phantom_bsp_global,
	&collision_log_render_global,
	&collision_log_detailed_global,
	&collision_log_extended_global,
	&collision_log_totals_only_global,
	&collision_log_time_global,
	&debug_obstacle_path_global,
	&debug_obstacle_path_on_failure_global,
	&debug_obstacle_path_start_point_x_global,
	&debug_obstacle_path_start_point_y_global,
	&debug_obstacle_path_start_surface_index_global,
	&debug_obstacle_path_goal_point_x_global,
	&debug_obstacle_path_goal_point_y_global,
	&debug_obstacle_path_goal_surface_index_global,
	&debug_camera_global,
	&debug_player_global,
	&debug_structure_global,
	&debug_bsp_global,
	&debug_input_global,
	&debug_permanent_decals_global,
	&debug_fog_planes_global,
	&decals_global,
	&debug_decals_global,
	&debug_object_lights_global,
	&debug_lights_global,
	&debug_biped_physics_global,
	&debug_biped_skip_update_global,
	&debug_biped_skip_collision_global,
	&debug_biped_limp_body_disable_global,
	&debug_collision_skip_objects_global,
	&debug_collision_skip_vectors_global,
	&debug_material_effects_global,
	&weather_global,
	&breakable_surfaces_global,
	&decals_global,
	&profile_graph_global,
	&profile_display_global,
	&profile_timebase_ticks_global,
	&profile_dump_frames_global,
	&profile_dump_lost_frames_global,
	&recover_saved_games_hack_global,
	&radiosity_quality_global,
	&radiosity_step_count_global,
	&radiosity_lines_global,
	&radiosity_normals_global,
	&structures_use_pvs_for_vs_global,
	&debug_texture_cache_global,
	&debug_detail_objects_global,
	&ai_render_global,
	&ai_render_all_actors_global,
	&ai_render_inactive_actors_global,
	&ai_render_lineoffire_crouching_global,
	&ai_render_lineoffire_global,
	&ai_render_lineofsight_global,
	&ai_render_ballistic_lineoffire_global,
	&ai_render_encounter_activeregion_global,
	&ai_render_vision_cones_global,
	&ai_render_current_state_global,
	&ai_render_detailed_state_global,
	&ai_render_props_global,
	&ai_render_props_web_global,
	&ai_render_props_no_friends_global,
	&ai_render_props_target_weight_global,
	&ai_render_props_unreachable_global,
	&ai_render_props_unopposable_global,
	&ai_render_idle_look_global,
	&ai_render_support_surfaces_global,
	&ai_render_recent_damage_global,
	&ai_render_threats_global,
	&ai_render_emotions_global,
	&ai_render_audibility_global,
	&ai_render_aiming_vectors_global,
	&ai_render_secondary_looking_global,
	&ai_render_targets_global,
	&ai_render_targets_last_visible_global,
	&ai_render_states_global,
	&ai_render_vitality_global,
	&ai_render_active_cover_seeking_global,
	&ai_render_evaluations_global,
	&ai_render_pursuit_global,
	&ai_render_shooting_global,
	&ai_render_trigger_global,
	&ai_render_projectile_aiming_global,
	&ai_render_aiming_validity_global,
	&ai_render_speech_global,
	&ai_render_teams_global,
	&ai_render_player_ratings_global,
	&ai_render_spatial_effects_global,
	&ai_render_firing_positions_global,
	&ai_render_gun_positions_global,
	&ai_render_burst_geometry_global,
	&ai_render_vehicle_avoidance_global,
	&ai_render_vehicles_enterable_global,
	&ai_render_melee_check_global,
	&ai_render_dialogue_variants_global,
	&ai_render_grenade_decisions_global,
	&ai_render_danger_zones_global,
	&ai_render_charge_decisions_global,
	&ai_render_control_global,
	&ai_render_activation_global,
	&ai_render_paths_global,
	&ai_render_paths_selected_only_global,
	&ai_render_paths_destination_global,
	&ai_render_paths_current_global,
	&ai_render_paths_failed_global,
	&ai_render_paths_raw_global,
	&ai_render_paths_smoothed_global,
	&ai_render_paths_avoided_global,
	&ai_render_paths_avoidance_segment_global,
	&ai_render_paths_avoidance_obstacles_global,
	&ai_render_paths_avoidance_search_global,
	&ai_render_paths_nodes_global,
	&ai_render_paths_nodes_all_global,
	&ai_render_paths_nodes_polygons_global,
	&ai_render_paths_nodes_costs_global,
	&ai_render_paths_nodes_closest_global,
	&ai_render_player_aiming_blocked_global,
	&ai_render_vector_avoidance_global,
	&ai_render_vector_avoidance_rays_global,
	&ai_render_vector_avoidance_sense_t_global,
	&ai_render_vector_avoidance_avoid_t_global,
	&ai_render_vector_avoidance_clear_time_global,
	&ai_render_vector_avoidance_weights_global,
	&ai_render_vector_avoidance_objects_global,
	&ai_render_vector_avoidance_intermediate_global,
	&ai_render_postcombat_global,
	&ai_print_pursuit_checks_global,
	&ai_print_rules_global,
	&ai_print_rule_values_global,
	&ai_print_major_upgrade_global,
	&ai_print_respawn_global,
	&ai_print_evaluation_statistics_global,
	&ai_print_communication_global,
	&ai_print_communication_player_global,
	&ai_print_vocalizations_global,
	&ai_print_placement_global,
	&ai_print_speech_global,
	&ai_print_speech_timers_global,
	&ai_print_allegiance_global,
	&ai_print_lost_speech_global,
	&ai_print_migration_global,
	&ai_print_automatic_migration_global,
	&ai_print_scripting_global,
	&ai_print_surprise_global,
	&ai_print_command_lists_global,
	&ai_print_damage_modifiers_global,
	&ai_print_secondary_looking_global,
	&ai_print_oversteer_global,
	&ai_print_conversations_global,
	&ai_print_killing_sprees_global,
	&ai_print_acknowledgement_global,
	&ai_print_unfinished_paths_global,
	&ai_print_bsp_transition_global,
	&ai_print_uncovering_global,
	&ai_profile_disable_global,
	&ai_profile_random_global,
	&ai_show_global,
	&ai_show_stats_global,
	&ai_show_actors_global,
	&ai_show_swarms_global,
	&ai_show_paths_global,
	&ai_show_line_of_sight_global,
	&ai_show_prop_types_global,
	&ai_show_sound_distance_global,
	&ai_debug_fast_los_global,
	&ai_debug_oversteer_disable_global,
	&ai_debug_evaluate_all_positions_global,
	&ai_debug_path_global,
	&ai_debug_path_start_freeze_global,
	&ai_debug_path_end_freeze_global,
	&ai_debug_path_flood_global,
	&ai_debug_path_maximum_radius_global,
	&ai_debug_path_attractor_global,
	&ai_debug_path_attractor_radius_global,
	&ai_debug_path_attractor_weight_global,
	&ai_debug_path_accept_radius_global,
	&ai_debug_ballistic_lineoffire_freeze_global,
	&ai_debug_communication_random_disabled_global,
	&ai_debug_communication_timeout_disabled_global,
	&ai_debug_communication_unit_repeat_disabled_global,
	&ai_debug_communication_focus_enable_global,
	&ai_debug_blind_global,
	&ai_debug_deaf_global,
	&ai_debug_invisible_player_global,
	&ai_debug_ignore_player_global,
	&ai_debug_flee_always_global,
	&ai_debug_force_all_active_global,
	&ai_debug_disable_wounded_sounds_global,
	&ai_debug_force_vocalizations_global,
	&ai_debug_force_crouch_global,
	&ai_debug_path_disable_smoothing_global,
	&ai_debug_path_disable_obstacle_avoidance_global,
	&ai_fix_defending_guard_firing_positions_global,
	&ai_fix_actor_variants_global,
	&controls_enable_crouch_global,
	&controls_swapped_global,
	&controls_enable_doubled_spin_global,
	&controls_swap_doubled_spin_state_global,
	&player0_look_yaw_rate_global,
	&player1_look_yaw_rate_global,
	&player2_look_yaw_rate_global,
	&player3_look_yaw_rate_global,
	&player0_look_pitch_rate_global,
	&player1_look_pitch_rate_global,
	&player2_look_pitch_rate_global,
	&player3_look_pitch_rate_global,
	&player_autoaim_global,
	&player_magnetism_global,
	&debug_player_teleport_global,
	&texture_cache_graph_global,
	&texture_cache_list_global,
	&director_camera_switch_fast_global,
	&debug_recording_global,
	&debug_recording_newlines_global,
	&debug_player_color_global,
	&debug_framerate_global,
	&display_framerate_global,
	&display_vblank_deltas_global,
	&framerate_throttle_global,
	&framerate_lock_global,
	&display_precache_progress_global,
	&debug_game_save_global,
	&allow_out_of_sync_global,
	&global_connection_dont_timeout_global,
	&find_all_fucked_up_shit_global,
	&run_game_scripts_global
};

short const hs_external_global_count = NUMBEROF(hs_external_globals);
