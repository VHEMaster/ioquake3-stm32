# Hosted executables augment the default linker script. For firmware, include
# the generated fragments inside SECTIONS before the ordinary .data/.bss rules.
function(ioq3_static_vm_linker_script output)
    set(data_placement "")
    set(bss_placement "")
    if(ARGC EQUAL 3)
        set(data_placement " > ${ARGV1} AT> ${ARGV2}")
        set(bss_placement " > ${ARGV1}")
    endif()

    set(data_script "")
    set(bss_script "")
    foreach(module IN ITEMS game cgame ui)
        string(APPEND data_script
            "  .ioq3_${module}_data : ALIGN(32)\n"
            "  {\n"
            "    ioq3_${module}_data_start = .;\n"
            "    *libbaseq3-${module}.a:*(.data .data.* .sdata .sdata.*)\n"
            "    ioq3_${module}_data_end = .;\n"
            "  }${data_placement}\n"
            "  ioq3_${module}_data_load = LOADADDR(.ioq3_${module}_data);\n")
        string(APPEND bss_script
            "  .ioq3_${module}_bss (NOLOAD) : ALIGN(32)\n"
            "  {\n"
            "    ioq3_${module}_bss_start = .;\n"
            "    *libbaseq3-${module}.a:*(.bss .bss.* .sbss .sbss.* COMMON)\n"
            "    ioq3_${module}_bss_end = .;\n"
            "  }${bss_placement}\n")
    endforeach()
    if(ARGC EQUAL 1)
        set(data_script "SECTIONS\n{\n${data_script}}\nINSERT BEFORE .data;\n")
        set(bss_script "SECTIONS\n{\n${bss_script}}\nINSERT BEFORE .bss;\n")
    endif()
    file(CONFIGURE OUTPUT "${output}-data.ld" CONTENT "${data_script}" @ONLY)
    file(CONFIGURE OUTPUT "${output}-bss.ld" CONTENT "${bss_script}" @ONLY)
endfunction()
