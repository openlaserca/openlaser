# PlatformIO pre-build script (OpenLaser)
#
# platform-gd32's builder/frameworks/_bare.py registers an unconditional
# post-build action:
#     $OBJDUMP -drwC $BUILD_DIR/firmware.elf > $BUILD_DIR/firmware.lst
# with unquoted paths. When the project path contains spaces the build fails
# AND the shell redirect creates a stray empty file at the first space-split
# path fragment (e.g. "D:\nextcloud\Openhost"). This script intercepts that one
# action and registers a correctly quoted equivalent instead.
#
# Remove once fixed upstream in CommunityGD32Cores/platform-gd32.

Import("env")  # noqa: F821  (provided by SCons)

_orig_add_post_action = env.AddPostAction


def _filtered_add_post_action(target, action):
    text = str(getattr(action, "cmdstr", "") or "") + " " + str(action)
    if ".lst" in text and "OBJDUMP" in text.upper():
        return _orig_add_post_action(
            target,
            env.VerboseAction(
                '"$OBJDUMP" -drwC "$BUILD_DIR/${PROGNAME}.elf" > "$BUILD_DIR/${PROGNAME}.lst"',
                "Building .pio/build/$PIOENV/${PROGNAME}.lst (quoted)",
            ),
        )
    return _orig_add_post_action(target, action)


env.AddPostAction = _filtered_add_post_action
