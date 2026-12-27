#!/bin/sh
# Puts the port shaders in headers, after changing them.
# Needs glslangValidator and xxd. There is no DXIL: none of them on Windows yet.
set -eu
cd "$(dirname "$0")"
for name in view3d roomart spriteart; do
    {
        echo "// SPDX-License-Identifier: AGPL-3.0-or-later"
        echo "// clang-format off"
        xxd -i -n ${name}_msl $name.metal
        if [ $name = spriteart ]; then
            glslangValidator --quiet -V --target-env vulkan1.0 -DSHAPE \
                -S frag $name.frag.glsl -o $name.shape.tmp
            xxd -i -n ${name}_shape $name.shape.tmp
            rm $name.shape.tmp
        fi
        for stage in vert frag; do
            glslangValidator --quiet -V --target-env vulkan1.0 -S $stage \
                $name.$stage.glsl -o $name.$stage.tmp
            xxd -i -n ${name}_$stage $name.$stage.tmp
            rm $name.$stage.tmp
        done
    } > ${name}_shaders.h
done
