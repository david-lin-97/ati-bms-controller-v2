# Edit following two lines to set component requirements (see docs)
idf_component_register(SRCS main.c ProcessCommand.c mscanf.c ControlManager.c CellObject.c PairingProcess.c Flash.c UartPeripherals.c Peripheral_IO.c
                        INCLUDE_DIRS ".")
