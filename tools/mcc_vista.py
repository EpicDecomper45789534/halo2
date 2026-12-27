"""Supplement marked MCC units with Vista declarations in a private build directory.

The original source files are untouched. Replacement headers in the MCC include
directory take precedence over generated headers, then unmodified Vista headers.
"""
from pathlib import Path
import re


VISTA = Path("versions/07.08.24.1808/source")
MARKER = '#include "mcc/vista.h"'
ASSERT_ROOT = r'c:\\mcc\\main\\h2\\prjh2a2\\original\\source'
INCLUDES = re.compile(r'^\s*#\s*include\s+"([\w./-]+)"', re.MULTILINE)
ID = re.compile(r'\b_string_id_\w+')
ID_FILE = 'tag_files/string_ids.h'


def assert_paths(text):
    text = text.replace(r'e:\\h2v\\main\\source', ASSERT_ROOT)
    return re.sub(r'(#define \S+\s+")\.\.(\\\\)', lambda m: m[1] + ASSERT_ROOT + m[2], text)


def adapt_header(name, text):
    text = assert_paths(text).replace("__asm int 3;", "__debugbreak();")
    text = text.replace("operator new(unsigned int size", "operator new(size_t size")
    if name == "saved_games/game_state.h":
        text = text.replace("long unaligned_size", "size_t unaligned_size").replace("long in_size", "size_t in_size")
    elif name == "rasterizer/rasterizer_globals.h":
        # The 40.0f clip scale is at 0xA0. The window fog members moved by 0x74.
        text = text.replace("\tbyte unknown90[0x5A]; /* 0x90 */\n", "")
        text = text.replace("\trender_projection projection;\n\ts_render_fog fog;",
                            "\trender_projection projection;\n\tbyte unknown_before_fog[0x74];\n\ts_render_fog fog;")
    elif name == "bitmaps/bitmaps.h":
        # Size override used by both pixel size queries. Other new fields are unidentified.
        text = text.replace("\t_bitmap_unknown13_bit,", "\t_bitmap_unknown13_bit,\n\t_bitmap_explicit_pixel_data_size_bit,")
        text = text.replace("\tlong cache_block_index[k_texture_size_count];",
                            "\tlong explicit_pixel_data_size;\n\tbyte unknown2c[20];\n\tlong cache_block_index[k_texture_size_count];")
        text += '\nstatic_assert(sizeof(bitmap_data) == 0xa8, "bitmap_data");\n'
    elif name == "saved_games/game_variant.h":
        text = text.replace("\tk_game_variant_type_count",
                            "\t_game_variant_type_medic,\n\t_game_variant_type_vip,\n"
                            "\t_game_variant_type_infection,\n\t_game_variant_type_headhunter,\n"
                            "\tk_game_variant_type_count")
        text = text.replace("\tk_built_in_game_variant_count",
                            "\t_built_in_game_variant_medic,\n\t_built_in_game_variant_vip,\n"
                            "\t_built_in_game_variant_infection,\n\tk_built_in_game_variant_count")
    elif name == "saved_games/saved_game_files_async_windows.h":
        text = text.replace("const *original_save_file);", "const *original_save_file, bool autosave);")
        text = text.replace("bool volatile *done);", "bool volatile *done, bool autosave);")
    elif name == "text/unicode.h":
        text = text.replace("unsigned int ustrnlen(", "size_t ustrnlen(")
    elif name == "saved_games/player_profile.h":
        # The default file stride is 0x12E0. The added profile data is unresolved.
        text = text.replace("byte unknown117A[142];", "byte unknown117A[354];")
        text += '\nstatic_assert(sizeof(s_player_profile) == 0x12dc, "s_player_profile");\n'
    elif name == "saved_games/saved_game_files.h":
        text = text.replace("\tk_number_of_saved_game_file_types,",
                            "\t_saved_game_file_type_game_variant_medic,\n"
                            "\t_saved_game_file_type_game_variant_vip,\n"
                            "\t_saved_game_file_type_game_variant_infection,\n"
                            "\t_saved_game_file_type_saved_film,\n"
                            "\tk_number_of_saved_game_file_types,")
        text = text.replace("k_last_game_variant_saved_game_file_type = _saved_game_file_type_game_variant_territories",
                            "k_last_game_variant_saved_game_file_type = _saved_game_file_type_game_variant_infection")
    elif name == "rasterizer/rasterizer_vertex_buffers.h":
        text = text.replace('#include "cseries/system_headers.h"', "")
    elif name == "objects/objects.h":
        # The header block references begin at 0x110 in an object datum.
        text = text.replace("object_header_block_reference original_node_orientations;",
                            "byte unknown108[4];\n\tobject_header_block_reference original_node_orientations;")
        text += '\nstatic_assert(sizeof(object_datum) == 0x130, "object_datum");\n'
    elif name == "units/units.h":
        # The seat acceleration data now extends to 0x2ec in a unit datum.
        # The predicted vehicle and the animation block are at 0x2ec and 0x384.
        text = text.replace("long predicted_vehicle_index;", "byte unknown184[56];\n\tlong predicted_vehicle_index;")
        text = text.replace("\tbyte unknown2ac[4];\n", "")
        text += '\nstatic_assert(sizeof(unit_datum) == 0x390, "unit_datum");\n'
    elif name == "ai/props.h":
        # clump_new_prop_init and clump_new_prop_absorb establish the new
        # field order. The state block now starts at 0x54.
        text = text.replace("short lighting;", "char lighting;")
        start = text.index("struct prop_datum\n{")
        end = text.index("\n};", start)
        text = text[:start] + """struct prop_datum
{
	short identifier;
	short importance;
	short type;
	short status;
	long object_index;
	long forced_retention_time;
	long next_prop_index;
	long first_prop_ref_index;
	long team_index;
	long actor_index;
	bool swarm;
	bool enemy;
	bool ally;
	bool player;
	bool ignore;
	bool ally_status_changed;
	bool sighted;
	bool greeted;
	real damage_sustained;
	real damage_inflicted;
	bool vocalized_investigate;
	bool vocalized_pursuit;
	bool vocalized_pursuit_failure;
	bool vocalized_remind;
	bool resurrecting;
	char current_pursuit_index;
	char num_discarded_areas;
	long last_fight_vocalize_time;
	zone_area_ref discarded_pursuit_areas[k_maximum_discarded_pursuit_areas];
	zone_area_ref pursuit_area;
	prop_state state;""" + text[end:]
        text += '\nstatic_assert(sizeof(prop_datum) == 0xbc, "prop_datum");\n'
        text += 'static_assert(sizeof(tracking_datum) == 0x120, "tracking_datum");\n'
    elif name == "networking/session/network_session.h":
        text = re.sub(r"(NETWORK_SESSION_H, )(1271|1280|1288|1296|1304|1319|1339|1344|1424)(?=[,)])",
                      lambda m: m[1] + str(int(m[2]) + 108), text)
        text = text.replace("_network_session_mode_post_game,",
                            "_network_session_mode_between_game,\n\t_network_session_mode_post_game,")
        text = text.replace("bool host_parameters_clear_end_game();",
                            "bool host_parameters_clear_end_game();\n\tbool host_parameters_clear_restart_game();"
                            "\n\tbool host_parameters_clear_out_of_sync();")
    elif name == "game/players.h":
        # player_new, player_reset and player_set_unit_index place the
        # spawn counter and action latch in the first eight bytes.
        start = text.index("struct player_datum\n{")
        end = text.index("\n};", start)
        datum = text[start:end]
        datum = datum.replace("\tshort spawn_count;\n", "")
        datum = re.sub(r"\tword latched_action_flags;[^\n]*\n", "", datum)
        datum = datum.replace("word flags;", "short spawn_count;\n\tword latched_action_flags;\n\tword flags;")
        datum = datum.replace("short machine_index;", "byte unknown1A[2];\n\tshort machine_index;")
        datum = datum[:datum.index("\tbyte illegal_position_timer;")] + datum[datum.index("\ts_player_configuration configuration;"):]
        datum = datum.replace("long aim_assist_object_index;", "byte unknown154[4];\n\tlong aim_assist_object_index;")
        datum = datum.replace("\tshort vehicle_ban_timer;\n", "")
        datum = datum.replace("long cached_target_untargeted_ticks;", "short vehicle_ban_timer;\n\tlong cached_target_untargeted_ticks;")
        datum = datum.replace("multiplayer_player_info multiplayer;", "byte unknown17C[20];\n\tmultiplayer_player_info multiplayer;")
        datum = datum.replace("byte unknown1BC[0x8];", "byte unknown1B0[0x14];")
        datum = datum.replace("long text_chat_destination;", "byte illegal_position_timer;\n\tchar sword_exploit_timer;\n\tshort melee_suppression_timer;\n\tlong text_chat_destination;")
        text = text[:start] + datum + text[end:]
        text += '\nstatic_assert(sizeof(player_datum) == 0x220, "player_datum");\n'
    elif name == "game/game_engine_ctf.h":
        text = text.replace("long defensive_team_index;", "byte unknown1F4[64];\n\tlong defensive_team_index;")
        text += '\nstatic_assert(sizeof(s_ctf_globals) == 0x248, "s_ctf_globals");\n'
    elif name == "game/game_engine_util.h":
        text = text.replace("k_maximum_teleporters = 16", "k_maximum_teleporters = 32")
    elif name == "game/game_statborg.h":
        # Twelve per-team stats. Each player's full record has stride 0x48.
        text = text.replace("k_statborg_entry_total_stat_count\n", "k_statborg_entry_total_stat_count = 12\n")
        start = text.index("\tshort kills_in_a_row;")
        end = text.index("\n};", start)
        text = text[:start] + """\tbyte unknown18[4];
	short multiple_kills;
	long last_kill_time;
	byte unknown24[4];
	short kills_in_a_row;
	short energy_blade_kills_in_a_row;
	byte unknown2C[0x1C];""" + text[end:]
        text += '\nstatic_assert(sizeof(s_game_statborg_player_stats) == 0x48, "s_game_statborg_player_stats");\n'
    elif name == "game/game_engine_internal.h":
        text = text.replace("c_game_statborg stats;", "c_game_statborg stats;\n\tbyte unknown888[8];")
        text += '\nstatic_assert(sizeof(s_game_engine_globals) == 0x10D4, "s_game_engine_globals");\n'
    elif name == "networking/transport/transport.h":
        text = text.replace("byte data[36];", "byte data[8];")
    elif name == "networking/session/network_session_membership.h":
        text = text.replace("long peer_map_progress_percentage;", "long peer_map_progress_percentage;\n\tsigned char peer_s3d_map_status;")
        text += '\nstatic_assert(sizeof(s_network_session_membership) == 0x22d8, "s_network_session_membership");\n'
    elif name == "networking/session/network_session_parameters.h":
        # Session parameters at 0x4948 and their transmitted copy at 0x6c08
        # establish the stride. The join flag is at 0x6bcc. Keep gaps opaque.
        text = text.replace("s_network_session_game_parameters game;", "byte unknown_before_game[0x10];\n\ts_network_session_game_parameters game;")
        text = text.replace("long simulation_protocol;", "long simulation_protocol;\n\tbyte unknown_before_next_game[0x10];")
        text = text.replace("char next_game_count;", "byte unknown_before_next_game_count[0xC68];\n\tchar next_game_count;")
        text = text.replace("short campaign_difficulty;", "short campaign_difficulty;\n\tbyte unknown_tail[0x398];")
        text = text.replace("bool remote_session_join_data_exists;", "byte unknown_before_join[4];\n\tbool remote_session_join_data_exists;")
        text = text.replace("long text_chat_repeater_peer_index;", "long text_chat_repeater_peer_index;\n\tbyte unknown_end[8];")
        text += '\nstatic_assert(sizeof(s_network_session_parameters) == 0x22c0, "s_network_session_parameters");\n'
    elif name == "networking/session/network_session_virtual_couch.h":
        text = text.replace("s_transport_secure_address host_address;", "s_transport_secure_address host_address;\n\tbyte unknown_host[28];")
    elif name == "ai/actors.h":
        # actor_datum grew from 0x898 to 0x8a0. The two added regions
        # have unknown contents. State starts at 0x88 and input at 0x234.
        text = text.replace("actor_state_data state;", "byte unknown84[4];\n\tactor_state_data state;")
        text = text.replace("bool arrived;", "byte unknown1A3[5];\n\tbool arrived;")
        text += '\nstatic_assert(sizeof(actor_datum) == 0x8a0, "actor_datum");\n'
    elif name == "interface/user_interface_memory.h":
        text = text.replace("unsigned int size", "size_t size")
    elif name == "architect/h2alang/h2alang.h":
        text = text.replace('load((long)utf8_string)', 'load((ptrdiff_t)utf8_string)').replace('void load(long id)', 'void load(ptrdiff_t id)')
    elif name == "physics/havok_utilities.h":
        text = text.replace('#include "physics/havok_math.h"', "")
    elif name == "effects/particle_states.h":
        text = '#include "math/integer_math.h"\n' + re.sub(
            r"__asm\s*\{\s*bsf ecx, states\s*mov state_index, ecx\s*\}", "_BitScanForward(&state_index, states);", text)
    elif name == "render/render_visible_geometry.h":
        text = '#include "math/integer_math.h"\n' + re.sub(
            r"long bit_index;\s*__asm\s*\{\s*mov ecx, NONE\s*bsf ecx, value\s*mov bit_index, ecx\s*\}\s*return bit_index;",
            "unsigned long index;\n\t\treturn _BitScanForward(&index, value) ? (long)index : NONE;", text)
    elif name == "cseries/debug_memory.h":
        text = text.replace("debug_malloc(unsigned int size", "debug_malloc(size_t size")
    elif name == "cseries/cseries.h":
        for ident in ("strlen_debug", "csstrnlen", "size", "buffer_size", "address", "align_address", "count"):
            text = text.replace("unsigned int " + ident, "size_t " + ident)
        text = text.replace("unsigned int mask = (1 << alignment_bits) - 1;",
                            "size_t mask = (long)((1ULL << alignment_bits) - 1);")
        text = text.replace("(unsigned int)pointer", "(size_t)pointer")
    elif name in ("cseries/allocation.h", "saved_games/game_state_allocation.h", "cache/physical_memory_map.h"):
        text = text.replace("ALLOCATE(unsigned int size", "ALLOCATE(size_t size")
    elif name == "memory/static_arrays.h":
        text = text.replace("unsigned long const *arguments", "size_t const *arguments")
        # The stack checks its own count before checking the requested index.
        text = text.replace("bool valid() const\n\t{\n\t\treturn m_count >= 0",
                            "bool valid(long index) const\n\t{\n"
                            "\t\tmatch_assert(STATIC_ARRAYS_H, 85, valid());\n"
                            "\t\treturn VALID_INDEX(index, m_count);\n\t}\n\n"
                            "\tbool valid() const\n\t{\n\t\treturn m_count >= 0")
        text = text.replace("index>=0 && index<m_count && m_count<=k_maximum_count", "valid(index)")
        start = text.index("template<long k_maximum_count>\nclass c_static_flags\n")
        end = text.index("template<long k_maximum_count>\nclass c_static_string", start)
        flags = text[start:end]
        flags = flags.replace("index>=0 && index<k_maximum_count", "VALID_INDEX(index, k_maximum_count)")
        flags = flags.replace("count>=0 && count<=k_maximum_count", "IN_RANGE_INCLUSIVE(count, 0, k_maximum_count)")
        text = text[:start] + flags.replace("k_maximum_count", "t_type_maximum_count") + text[end:]
        lines = {19: 31, 20: 32, 38: 63, 57: 86, 58: 87, 59: 89, 61: 91, 62: 92, 64: 96, 65: 97, 89: 127, 91: 129,
                 354: 845, 381: 872, 382: 873, 555: 1306, 556: 1307, 592: 1343, 623: 1454,
                 634: 1465, 646: 1477, 731: 1588, 770: 1879, 781: 1890, 782: 1891, 789: 1900,
                 791: 1902, 898: 2090, 909: 2101}
        text = re.sub(r"(STATIC_ARRAYS_H, )(\d+),", lambda m: f"{m[1]}{lines.get(int(m[2]), int(m[2]))},", text)
    elif name == "scenario/scenario.h":
        text = text.replace("void *address;\n\tunsigned long unused[1];", "void *__ptr32 address;\n\tunsigned long unused[1];")
        text += '\nstatic_assert(sizeof(scenario_structure_bsp_reference) == 0x44, "bsp reference");\n'
    elif name == "memory/data.h":
        text = text.replace("\tvoid *data;\n\tvoid *in_use_bit_vector;\n};",
                            "\tshort isolated_next_identifier;\n\t__int64 data_ofs;\n"
                            "\t__int64 in_use_bit_vector_ofs;\n};\n"
                            'static_assert(sizeof(s_data_array) == 0x58, "s_data_array");')
    elif name == "math/integer_math.h":
        start = text.index("inline int least_significant_bit(int value)\n{")
        end = text.index("\n}", start) + 2
        text = text[:start] + """extern "C" unsigned char _BitScanForward(unsigned long *, unsigned long);
inline int least_significant_bit(int value)
{
    unsigned long bit;
    _BitScanForward(&bit, value);
    return bit;
}""" + text[end:]
    elif name == "math/random_math.h":
        text = re.sub(r"match_header_line_base\((\d+)\)", lambda m: f"match_header_line_base({int(m[1]) + 3})", text)
    elif name == "math/color_math.h":
        text = text.replace("REAL_MATH_H, 2179,", "REAL_MATH_H, 2180,")
    elif name == "tag_files/tag_groups.h":
        # MCC stores a 32-bit offset in tag blocks and tag data.
        text = text.replace("void *address; // of 2004, for code that is not converted yet", "void *__ptr32 address;")
    elif name == "tag_files/tag_group_access.h":
        access = Path("versions/1.3248.0.0/source/tag_files/tag_group_access.h")
        text = access.read_text().replace('#include "tag_files/tag_groups.h"\n', '')
    elif name == "math/real_math.h":
        # After the 2D vector routines the MCC header lines advance by one.
        text = re.sub(r"(match_header_line_base\(|REAL_MATH_H, )(\d{4})",
                      lambda m: m[1] + str(int(m[2]) + 1), text)
        start = text.index("inline long real_to_long_round(real x)\n{")
        end = text.index("\n}", start) + 2
        text = text[:start] + """#include <xmmintrin.h>
inline long real_to_long_round(real x)
{
    return _mm_cvt_ss2si(_mm_set_ss(x));
}""" + text[end:]
    elif name == "cseries/profile.h":
        start = text.index("#ifdef _XBOX\ninline __int64 RDTSC")
        end = text.index("\n}", start) + 2
        text = text[:start] + """extern "C" unsigned __int64 __rdtsc();
inline __int64 RDTSC(void) { return __rdtsc(); }""" + text[end:]
    return text


def write_header(root, name, text):
    path = root / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="latin1", newline="\n")


def include_options(source, build, version):
    """Return additional compiler arguments for an explicitly opted-in unit."""
    text = Path(source).read_text(encoding="latin1")
    if not text.startswith(MARKER):
        return []
    include = version / "include"
    generated = build / "vista"
    ids = set(ID.findall(text))
    todo = INCLUDES.findall(text)
    visited = set()
    while todo:
        name = todo.pop()
        if name in visited or ".." in Path(name).parts or Path(name).is_absolute():
            continue
        visited.add(name)
        path = include / name
        if not path.is_file():
            path = VISTA / name
        if not path.is_file() or name == ID_FILE:
            continue
        original = path.read_text(encoding="latin1")
        header = adapt_header(name, original) if path == VISTA / name else original
        if original != header:
            write_header(generated, name, header)
        ids.update(ID.findall(header))
        todo.extend(INCLUDES.findall(header))

    # The MSVC frontend throws BufferOverflow on large symbol tables. Wibo
    # cannot handle that C++ exception. All the string IDs have explicit
    # initializers, so omitting unused names leaves the remaining values intact.
    if ID_FILE in visited:
        ids.update(("_string_id_invalid", "_string_id_empty_string"))
        header = (VISTA / ID_FILE).read_text(encoding="latin1")
        header = re.sub(r'^\s*(_string_id_\w+)\s*=.*$', lambda m: m[0] if m[1] in ids else "",
                        header, flags=re.MULTILINE)
        write_header(generated, ID_FILE, header)
    return [f"/I{root}" for root in (include, generated, VISTA)]
