# apply_core_patches.py - PlatformIO pre-script: apply OpenLaser patches to the
# pinned grblHAL core submodule (third_party/grbl) before building.
#
# Part of OpenLaser. GPLv3-or-later (see LICENSE).
#
# The core is a git submodule pinned to a fixed commit and is not modified in
# place in the OpenLaser repo. Each patches/grbl-*.patch is applied with
# `git apply`; a patch that is already applied (reverse-applies cleanly) is
# skipped, so builds are idempotent. A patch that neither applies nor is
# already applied stops the build with an error.
#
# Patched code is only active where the corresponding OPENLASER_* macro is
# defined (see each patch and THIRD_PARTY.md).

import glob
import os
import subprocess
import sys

Import("env")  # noqa: F821  (PlatformIO SCons global)

project_dir = env.subst("$PROJECT_DIR")  # noqa: F821
core_dir = os.path.join(project_dir, "third_party", "grbl")
patches = sorted(glob.glob(os.path.join(project_dir, "patches", "grbl-*.patch")))


def git_apply(args, patch):
    return subprocess.run(["git", "-C", core_dir, "apply"] + args + [patch],
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE).returncode == 0


for patch in patches:
    name = os.path.basename(patch)
    if git_apply(["--check", "--reverse"], patch):
        continue  # already applied
    if git_apply(["--check"], patch) and git_apply([], patch):
        print("OpenLaser: applied core patch %s" % name)
        continue
    sys.stderr.write("OpenLaser: core patch %s does not apply to third_party/grbl "
                     "(submodule at an unexpected commit?)\n" % name)
    env.Exit(1)  # noqa: F821
