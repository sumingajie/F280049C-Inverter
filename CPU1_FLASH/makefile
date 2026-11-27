################################################################################
# Automatically-generated file. Do not edit!
################################################################################

SHELL = cmd.exe

CG_TOOL_ROOT := D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS

GEN_OPTS__FLAG := --cmd_file="syscfg/board.opt" --cmd_file="syscfg/c2000ware_libraries.opt" 
GEN_CMDS__FLAG := 

ORDERED_OBJS += \
"./syscfg/board.obj" \
"./syscfg/c2000ware_libraries.obj" \
"./main.obj" \
"./Algo/Src/Filter.obj" \
"./Algo/Src/Pid.obj" \
"./Algo/Src/Qpr.obj" \
"./Algo/Src/RMS.obj" \
"./Algo/Src/Sin.obj" \
"./App/Src/APP_Deps.obj" \
"./App/Src/DCAC.obj" \
"./Bsp/Src/Comper.obj" \
"./Bsp/Src/Key.obj" \
"./Bsp/Src/MyADC.obj" \
"./Bsp/Src/MyDAC.obj" \
"./Bsp/Src/MyI2C.obj" \
"./Bsp/Src/MySCI.obj" \
"./Bsp/Src/Timer.obj" \
"./Hardware/Src/OLED.obj" \
"./Hardware/Src/OLED_Data.obj" \
"./device/device.obj" \
"./device/f28004x_codestartbranch.obj" \
"../28004x_generic_flash_lnk.cmd" \
"D:/CCS20/C2000Ware_26_01_00_00/driverlib/f28004x/driverlib/ccs/Debug/driverlib.lib" \
$(GEN_CMDS__FLAG) \
-lc2000ware_libraries.cmd.genlibs \
-llibc.a \

-include ../makefile.init

RM := DEL /F
RMDIR := RMDIR /S/Q

# All of the sources participating in the build are defined here
-include sources.mk
-include subdir_vars.mk
-include Algo/Src/subdir_vars.mk
-include App/Src/subdir_vars.mk
-include Bsp/Src/subdir_vars.mk
-include Hardware/Src/subdir_vars.mk
-include device/subdir_vars.mk
-include subdir_rules.mk
-include Algo/Src/subdir_rules.mk
-include App/Src/subdir_rules.mk
-include Bsp/Src/subdir_rules.mk
-include Hardware/Src/subdir_rules.mk
-include device/subdir_rules.mk
-include objects.mk

ifneq ($(MAKECMDGOALS),clean)
ifneq ($(strip $(C55_DEPS)),)
-include $(C55_DEPS)
endif
ifneq ($(strip $(C_UPPER_DEPS)),)
-include $(C_UPPER_DEPS)
endif
ifneq ($(strip $(S67_DEPS)),)
-include $(S67_DEPS)
endif
ifneq ($(strip $(S62_DEPS)),)
-include $(S62_DEPS)
endif
ifneq ($(strip $(S_DEPS)),)
-include $(S_DEPS)
endif
ifneq ($(strip $(OPT_DEPS)),)
-include $(OPT_DEPS)
endif
ifneq ($(strip $(C??_DEPS)),)
-include $(C??_DEPS)
endif
ifneq ($(strip $(ASM_UPPER_DEPS)),)
-include $(ASM_UPPER_DEPS)
endif
ifneq ($(strip $(S??_DEPS)),)
-include $(S??_DEPS)
endif
ifneq ($(strip $(C64_DEPS)),)
-include $(C64_DEPS)
endif
ifneq ($(strip $(CXX_DEPS)),)
-include $(CXX_DEPS)
endif
ifneq ($(strip $(S64_DEPS)),)
-include $(S64_DEPS)
endif
ifneq ($(strip $(CLA_DEPS)),)
-include $(CLA_DEPS)
endif
ifneq ($(strip $(S55_DEPS)),)
-include $(S55_DEPS)
endif
ifneq ($(strip $(SV7A_DEPS)),)
-include $(SV7A_DEPS)
endif
ifneq ($(strip $(C62_DEPS)),)
-include $(C62_DEPS)
endif
ifneq ($(strip $(C67_DEPS)),)
-include $(C67_DEPS)
endif
ifneq ($(strip $(K_DEPS)),)
-include $(K_DEPS)
endif
ifneq ($(strip $(C_DEPS)),)
-include $(C_DEPS)
endif
ifneq ($(strip $(CC_DEPS)),)
-include $(CC_DEPS)
endif
ifneq ($(strip $(C++_DEPS)),)
-include $(C++_DEPS)
endif
ifneq ($(strip $(C43_DEPS)),)
-include $(C43_DEPS)
endif
ifneq ($(strip $(S43_DEPS)),)
-include $(S43_DEPS)
endif
ifneq ($(strip $(ASM_DEPS)),)
-include $(ASM_DEPS)
endif
ifneq ($(strip $(S_UPPER_DEPS)),)
-include $(S_UPPER_DEPS)
endif
ifneq ($(strip $(CPP_DEPS)),)
-include $(CPP_DEPS)
endif
ifneq ($(strip $(SA_DEPS)),)
-include $(SA_DEPS)
endif
endif

-include ../makefile.defs

# Add inputs and outputs from these tool invocations to the build variables 
EXE_OUTPUTS += \
F280049C.out 

EXE_OUTPUTS__QUOTED += \
"F280049C.out" 


# All Target
all: $(OBJS) $(CMD_SRCS) $(LIB_SRCS) $(GEN_CMDS)
	@$(MAKE) --no-print-directory -Onone "F280049C.out"

# Tool invocations
F280049C.out: $(OBJS) $(CMD_SRCS) $(LIB_SRCS) $(GEN_CMDS)
	@echo 'Building target: "$@"'
	@echo 'Invoking: C2000 Linker'
	"D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/bin/cl2000" -v28 -ml -mt --cla_support=cla2 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu0 -Ooff --fp_mode=relaxed --define=DEBUG --define=_FLASH --diag_suppress=10063 --diag_warning=225 --diag_wrap=off --display_error_number --gen_func_subsections=on --abi=eabi -z -m"F280049C.map" --heap_size=0x200 --stack_size=0x3F8 --warn_sections -i"D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/lib" -i"D:/CCS20/C2000Ware_26_01_00_00" -i"D:/project/Power/TI/F280049C/CPU1_FLASH/syscfg" -i"D:/CCS20/ccs/tools/compiler/ti-cgt-c2000_22.6.2.LTS/include" --reread_libs --define=_FLASH --diag_wrap=off --display_error_number --xml_link_info="F280049C_linkInfo.xml" --entry_point=code_start --rom_model -o "F280049C.out" $(ORDERED_OBJS)
	@echo 'Finished building target: "$@"'
	@echo ' '

# Other Targets
clean:
	-$(RM) $(GEN_MISC_FILES__QUOTED)$(GEN_FILES__QUOTED)$(EXE_OUTPUTS__QUOTED)
	-$(RM) "syscfg\board.obj" "syscfg\c2000ware_libraries.obj" "main.obj" "Algo\Src\Filter.obj" "Algo\Src\Pid.obj" "Algo\Src\Qpr.obj" "Algo\Src\RMS.obj" "Algo\Src\Sin.obj" "App\Src\APP_Deps.obj" "App\Src\DCAC.obj" "Bsp\Src\Comper.obj" "Bsp\Src\Key.obj" "Bsp\Src\MyADC.obj" "Bsp\Src\MyDAC.obj" "Bsp\Src\MyI2C.obj" "Bsp\Src\MySCI.obj" "Bsp\Src\Timer.obj" "Hardware\Src\OLED.obj" "Hardware\Src\OLED_Data.obj" "device\device.obj" "device\f28004x_codestartbranch.obj" 
	-$(RM) "syscfg\board.d" "syscfg\c2000ware_libraries.d" "main.d" "Algo\Src\Filter.d" "Algo\Src\Pid.d" "Algo\Src\Qpr.d" "Algo\Src\RMS.d" "Algo\Src\Sin.d" "App\Src\APP_Deps.d" "App\Src\DCAC.d" "Bsp\Src\Comper.d" "Bsp\Src\Key.d" "Bsp\Src\MyADC.d" "Bsp\Src\MyDAC.d" "Bsp\Src\MyI2C.d" "Bsp\Src\MySCI.d" "Bsp\Src\Timer.d" "Hardware\Src\OLED.d" "Hardware\Src\OLED_Data.d" "device\device.d" 
	-$(RM) "device\f28004x_codestartbranch.d" 
	-$(RMDIR) $(GEN_MISC_DIRS__QUOTED)
	-@echo 'Finished clean'
	-@echo ' '

.PHONY: all clean dependents
.SECONDARY:

-include ../makefile.targets

