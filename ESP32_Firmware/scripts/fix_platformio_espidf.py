"""Apply narrow build fixes for the ESP-IDF/PlatformIO Windows toolchain."""

Import("env")

import os


def patch_once(path, old, new, description):
    with open(path, "r", encoding="utf-8") as source_file:
        source = source_file.read()

    if new in source:
        return
    if old in source:
        source = source.replace(old, new, 1)
        with open(path, "w", encoding="utf-8", newline="") as source_file:
            source_file.write(source)
        print("Applied PlatformIO compatibility fix: " + description)
    else:
        raise RuntimeError("Unexpected toolchain source while applying " + description)


idf_dir = env.PioPlatform().get_package_dir("framework-espidf")
platform_dir = env.PioPlatform().get_dir()
if not idf_dir or not platform_dir:
    raise RuntimeError("PlatformIO did not provide its ESP-IDF/platform package paths")

# ESP-IDF 6.1 names this output crt_bundle; the custom target used a stale name.
patch_once(
    os.path.join(idf_dir, "components", "mbedtls", "CMakeLists.txt"),
    "add_custom_target(custom_bundle DEPENDS ${cert_bundle})",
    "add_custom_target(custom_bundle DEPENDS ${crt_bundle})",
    "certificate bundle dependency",
)

# PlatformIO passes every linker fragment as a command-line argument. On Windows
# projects with RainMaker/ESP-SR this can exceed cmd.exe's command length limit.
platform_builder = os.path.join(
    platform_dir, "builder", "frameworks", "espidf.py"
)
fragment_setup_old = '    args = {\n        "script": os.path.join(FRAMEWORK_DIR, "tools", "ldgen", "ldgen.py"),'
fragment_setup_new = (
    '    fragment_list_path = os.path.join(BUILD_DIR, "pio_linker_fragments.txt")\n'
    '    with open(fragment_list_path, "w", encoding="utf-8") as fragment_file:\n'
    '        for fragment_path in linker_script_fragments:\n'
    '            fragment_file.write(fs.to_unix_path(fragment_path) + "\\n")\n\n'
    '    args = {\n'
    '        "script": os.path.join(FRAMEWORK_DIR, "tools", "ldgen", "ldgen.py"),'
)
patch_once(
    platform_builder,
    fragment_setup_old,
    fragment_setup_new,
    "write linker fragments to a response file",
)

patch_once(
    platform_builder,
    '--config "{config}" --fragments {fragments} --output $TARGET ',
    '--config "{config}" --fragments-list "{fragments}" --output $TARGET ',
    "pass linker fragments through a response file",
)

patch_once(
    platform_builder,
    '        "fragments": " ".join(\n'
    '            [\'"%s"\' % fs.to_unix_path(f) for f in linker_script_fragments]\n'
    '        ),',
    '        "fragments": fragment_list_path,',
    "use the response-file path instead of expanding its contents",
)

# Teach ESP-IDF's existing --fragments-list option to read that response file.
ldgen = os.path.join(idf_dir, "tools", "ldgen", "ldgen.py")
patch_once(
    ldgen,
    "    if args.fragments_list:\n        fragment_files = args.fragments_list.split(';')",
    "    if args.fragments_list:\n"
    "        if os.path.isfile(args.fragments_list):\n"
    "            with open(args.fragments_list, encoding=\"utf-8\") as fragment_file:\n"
    "                fragment_files = [line.strip() for line in fragment_file if line.strip()]\n"
    "        else:\n"
    "            fragment_files = args.fragments_list.split(';')",
    "read linker fragments from a response file",
)
