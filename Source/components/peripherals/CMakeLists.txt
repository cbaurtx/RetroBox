# Set usual component variables
set(COMPONENT_SRCS "i2c_rot_btn/i2c_rot_btn.c"
                   "ir/ir.c")
set(COMPONENT_ADD_INCLUDEDIRS "./i2c_rot_btn"
                              "./ir" )
set(COMPONENT_REQUIRES ulp driver audio_pipeline)
register_component()

set(ulp_app_name "ulp_main")
set(ulp_riscv_sources "i2c_rot_btn/ulp/riscv_main.c")
set(ulp_exp_dep_srcs "i2c_rot_btn/i2c_rot_btn.c")
ulp_embed_binary(${ulp_app_name} "${ulp_riscv_sources}" "${ulp_exp_dep_srcs}")
