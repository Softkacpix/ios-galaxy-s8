/* Compile a small fragment shader to a Bifrost binary blob.
 * Used to bring up the Galaxy S8 (Mali-G71) GPU without a driver.
 *
 *   bifrost_blob R G B > shader.bin
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compiler/nir/nir.h"
#include "compiler/nir/nir_builder.h"
#include "panfrost/compiler/bifrost_compile.h"
#include "panfrost/util/pan_ir.h"
#include "util/u_dynarray.h"

int
main(int argc, char **argv)
{
   float r = argc > 1 ? (float)atof(argv[1]) : 0.0f;
   float g = argc > 2 ? (float)atof(argv[2]) : 0.0f;
   float b = argc > 3 ? (float)atof(argv[3]) : 0.0f;

   nir_builder nb = nir_builder_init_simple_shader(MESA_SHADER_FRAGMENT,
                                                  &bifrost_nir_options_v6,
                                                  "clear");
   nir_shader *sh = nb.shader;
   nir_variable *out = nir_variable_create(sh, nir_var_shader_out,
                                           glsl_vec4_type(), "o0");
   out->data.location = FRAG_RESULT_DATA0;
   out->data.driver_location = 0;
   nir_store_var(&nb, out, nir_imm_vec4(&nb, r, g, b, 1.0f), 0xf);

   struct panfrost_compile_inputs in;
   memset(&in, 0, sizeof(in));
   in.gpu_id = 0x6000;                  /* arch 6, product 0x60: Mali-G71 */

   bifrost_preprocess_nir(sh, in.gpu_id);

   struct util_dynarray bin;
   util_dynarray_init(&bin, NULL);
   struct pan_shader_info info;
   memset(&info, 0, sizeof(info));
   bifrost_compile_shader_nir(sh, &in, &bin, &info);

   fprintf(stderr, "blob %u bytes, work regs %u, outputs %#llx, discards %d\n",
           bin.size, info.work_reg_count, (unsigned long long)info.outputs_written,
           info.fs.can_discard);
   fwrite(bin.data, 1, bin.size, stdout);
   return 0;
}
