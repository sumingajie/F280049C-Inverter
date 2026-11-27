################################################################################
# Automatically-generated file. Do not edit!
################################################################################

SHELL = cmd.exe

# Each subdirectory must supply rules for building sources it contributes
Algo/Src/%.obj: ../Algo/Src/%.c $(GEN_OPTS) | $(GEN_FILES) $(GEN_MISC_FILES)
	@echo 'Building file: "$<"'
	@echo 'Invoking: C2000 Compiler'
	"D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/bin/cl2000" -v28 -ml -mt --cla_support=cla2 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu0 -Ooff --fp_mode=relaxed --include_path="D:/project/Power/TI/F280049C/Hardware/Inc" --include_path="D:/project/Power/TI/F280049C/Algo/Inc" --include_path="D:/project/Power/TI/F280049C/Bsp/Inc" --include_path="D:/project/Power/TI/F280049C/App/Inc" --include_path="D:/project/Power/TI/F280049C" --include_path="D:/CCS20/C2000Ware_26_01_00_00" --include_path="D:/project/Power/TI/F280049C/device" --include_path="D:/CCS20/C2000Ware_26_01_00_00/driverlib/f28004x/driverlib/" --include_path="D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/include" --define=DEBUG --define=_FLASH --diag_suppress=10063 --diag_warning=225 --diag_wrap=off --display_error_number --gen_func_subsections=on --abi=eabi --preproc_with_compile --preproc_dependency="Algo/Src/$(basename $(<F)).d_raw" --include_path="D:/project/Power/TI/F280049C/CPU1_FLASH/syscfg" --obj_directory="Algo/Src" $(GEN_OPTS__FLAG) "$<"
	@echo 'Finished building: "$<"'
	@echo ' '

Algo/Src/Qpr.obj: ../Algo/Src/Qpr.c $(GEN_OPTS) | $(GEN_FILES) $(GEN_MISC_FILES)
	@echo 'Building file: "$<"'
	@echo 'Invoking: C2000 Compiler'
	"D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/bin/cl2000" -v28 -ml -mt --cla_support=cla2 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu0 -Ooff --fp_mode=relaxed --include_path="D:/project/Power/TI/F280049C/Hardware/Inc" --include_path="D:/project/Power/TI/F280049C/Algo/Inc" --include_path="D:/project/Power/TI/F280049C/Bsp/Inc" --include_path="D:/project/Power/TI/F280049C/App/Inc" --include_path="D:/project/Power/TI/F280049C" --include_path="D:/CCS20/C2000Ware_26_01_00_00" --include_path="D:/project/Power/TI/F280049C/device" --include_path="D:/CCS20/C2000Ware_26_01_00_00/driverlib/f28004x/driverlib/" --include_path="D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/include" --define=DEBUG --define=_FLASH --c99 --diag_suppress=10063 --diag_warning=225 --diag_wrap=off --display_error_number --gen_func_subsections=on --abi=eabi --preproc_with_compile --preproc_dependency="Algo/Src/$(basename $(<F)).d_raw" --include_path="D:/project/Power/TI/F280049C/CPU1_FLASH/syscfg" --obj_directory="Algo/Src" $(GEN_OPTS__FLAG) "$<"
	@echo 'Finished building: "$<"'
	@echo ' '


