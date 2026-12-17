"""Use ELF load segments for ESP32 image generation on every host OS.

The section-based default can fail when two separate flash sections share one
64 KiB MMU page. PT_LOAD headers already describe the linker's loadable ranges,
including alignment padding. --use_segments is a standard esptool v4 option.
The app descriptor ELF SHA256 is kept at its normal offset (0xb0).
"""

Import("env")

                                                                           
                                                                            
                                                                               
action = env["BUILDERS"]["ElfToBin"].action
if "--use_segments" not in action.cmd_list:
    action.cmd_list = action.cmd_list.replace(
        " elf2image ", " elf2image --use_segments "
    )
if "--use_segments" not in action.cmd_list:
    raise RuntimeError("Cannot enable ESP32 ELF segment image generation")
