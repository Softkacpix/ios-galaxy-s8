/* Compile a small shader to a Bifrost binary blob.
 * Used to bring up the Galaxy S8 (Mali-G71) GPU without a driver.
 *
 *   bifrost_blob fs R G B > shader.bin   constant colour fragment shader
 *   bifrost_blob vs > shader.bin         full-screen triangle vertex shader
 *
 * The vertex shader takes one vec2 attribute (3 vertices) and writes it to
 * gl_Position with z = 0, w = 1. Give it -1,-1  3,-1  -1,3 to cover the
 * screen.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compiler/nir/nir.h"
#include "compiler/nir/nir_builder.h"
#include "panfrost/compiler/bifrost_compile.h"
#include "panfrost/util/pan_ir.h"
#include "util/u_dynarray.h"

static void
build_fs(nir_builder *nb, float r, float g, float b)
{
   nir_shader *sh = nb->shader;
   nir_variable *out = nir_variable_create(sh, nir_var_shader_out,
                                           glsl_vec4_type(), "o0");
   out->data.location = FRAG_RESULT_DATA0;
   out->data.driver_location = 0;
   nir_store_var(nb, out, nir_imm_vec4(nb, r, g, b, 1.0f), 0xf);
}

/* The full driver turns the viewport sysvals into uniform loads. This tool
 * has no uniforms, so use an identity viewport: the shader then writes clip
 * space and the hardware does the rest. */
static bool
lower_viewport(nir_builder *b, nir_intrinsic_instr *intr, void *data)
{
   b->cursor = nir_before_instr(&intr->instr);

   if (intr->intrinsic == nir_intrinsic_load_viewport_scale) {
      nir_def_rewrite_uses(&intr->def,
                               nir_imm_vec4(b, 1.0f, 1.0f, 1.0f, 1.0f));
      return true;
   }
   if (intr->intrinsic == nir_intrinsic_load_viewport_offset) {
      nir_def_rewrite_uses(&intr->def,
                               nir_imm_vec4(b, 0.0f, 0.0f, 0.0f, 0.0f));
      return true;
   }
   return false;
}

static void
build_vs(nir_builder *nb)
{
   nir_shader *sh = nb->shader;

   /* One vec2 attribute, 3 vertices: a triangle that covers clip space. */
   nir_variable *in = nir_variable_create(sh, nir_var_shader_in,
                                          glsl_vec2_type(), "p");
   in->data.location = 0;
   in->data.driver_location = 0;
   sh->num_inputs = 1;

   nir_def *p = nir_load_var(nb, in);

   nir_variable *pos =
      nir_variable_create(sh, nir_var_shader_out, glsl_vec4_type(), "pos");
   pos->data.location = VARYING_SLOT_POS;
   pos->data.driver_location = 0;
   nir_store_var(nb, pos,
                 nir_vec4(nb, nir_channel(nb, p, 0), nir_channel(nb, p, 1),
                          nir_imm_float(nb, 0.0f), nir_imm_float(nb, 1.0f)),
                 0xf);
}

int
main(int argc, char **argv)
{
   bool vs = argc > 1 && !strcmp(argv[1], "vs");
   float r = argc > 2 ? (float)atof(argv[2]) : 0.0f;
   float g = argc > 3 ? (float)atof(argv[3]) : 0.2f;
   float b = argc > 4 ? (float)atof(argv[4]) : 0.6f;

   nir_builder nb = nir_builder_init_simple_shader(
      vs ? MESA_SHADER_VERTEX : MESA_SHADER_FRAGMENT, &bifrost_nir_options_v6,
      vs ? "tri" : "clear");

   if (vs)
      build_vs(&nb);
   else
      build_fs(&nb, r, g, b);

   struct panfrost_compile_inputs in;
   memset(&in, 0, sizeof(in));
   in.gpu_id = 0x6000;                  /* arch 6, product 0x60: Mali-G71 */

   bifrost_preprocess_nir(nb.shader, in.gpu_id);

   struct util_dynarray bin;
   util_dynarray_init(&bin, NULL);
   struct pan_shader_info info;
   memset(&info, 0, sizeof(info));
   if (vs)
      nir_shader_intrinsics_pass(nb.shader, lower_viewport,
                                nir_metadata_block_index | nir_metadata_dominance,
                                NULL);

   bifrost_compile_shader_nir(nb.shader, &in, &bin, &info);

   fprintf(stderr, "blob %u bytes, work regs %u, outputs %#llx, tls %u\n",
           bin.size, info.work_reg_count, (unsigned long long)info.outputs_written,
           info.tls_size);
   fwrite(bin.data, 1, bin.size, stdout);
   return 0;
}
