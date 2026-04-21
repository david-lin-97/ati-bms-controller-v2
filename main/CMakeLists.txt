# Edit following two lines to set component requirements (see docs)
idf_component_register(SRCS main.c ProcessCommand.c mscanf.c BpuPairingProcess.c app_nvs.c Wifi.c ControlManager.c CellDataProcess.c CellObject.c PairingProcess.c 
                            ExternalPairingProcess.c Flash.c UartPeripherals.c Adc.c Peripheral_IO.c Http.c net_logging.c udp_client.c tcp_client.c mqtt_pub.c 
                            http_client.c LedStatusUpdate.c
                        INCLUDE_DIRS "."
                        EMBED_FILES webpage/app.css webpage/app.js webpage/index.html webpage/jquery-3.3.1.min.js webpage/config.html webpage/config.js webpage/CellPlot.html)
