// Copyright (C) 1991-2013 Altera Corporation
// Your use of Altera Corporation's design tools, logic functions 
// and other software and tools, and its AMPP partner logic 
// functions, and any output files from any of the foregoing 
// (including device programming or simulation files), and any 
// associated documentation or information are expressly subject 
// to the terms and conditions of the Altera Program License 
// Subscription Agreement, Altera MegaCore Function License 
// Agreement, or other applicable license agreement, including, 
// without limitation, that your use is for the sole purpose of 
// programming logic devices manufactured by Altera and sold by 
// Altera or its authorized distributors.  Please refer to the 
// applicable agreement for further details.

module topmodule
(
// {ALTERA_ARGS_BEGIN} DO NOT REMOVE THIS LINE!
   nLWR,
   nUWR,
   nVRES,
   nROM_CE,
   nCE0,
   nCART_CE,
   LED,
   EN_BTN,
   nCAS0,
   nDATA_BUS_OE,
   VD,
   VA
// {ALTERA_ARGS_END} DO NOT REMOVE THIS LINE!
);

// {ALTERA_IO_BEGIN} DO NOT REMOVE THIS LINE!
input          nLWR;
input          nUWR;
input          nVRES;
output         nROM_CE;
input          nCE0;
output         nCART_CE;
output         LED;
input          EN_BTN;
input          nCAS0;
output         nDATA_BUS_OE;
inout	[15:0]   VD;
input	[21:1]   VA;

// {ALTERA_IO_END} DO NOT REMOVE THIS LINE!
// {ALTERA_MODULE_BEGIN} DO NOT REMOVE THIS LINE!

wire f_armed;

assign LED = EN_BTN & f_armed;

GenieCommander #(.NUM_SLOTS(6)) genie_commander (
                              .address_in(VA),           // 21-bit console address bus
                              .n_cs_in(nCE0),            // Chip select signal (active-low)
                              .n_oe_in(nCAS0),           // Output enable signal (active-low)
                              .n_uwr_in(nUWR),           // Upper byte write enable signal (active-low)
                              .n_lwr_in(nLWR),           // Lower byte write enable signal (active-low)
                              .enable_in(EN_BTN),        // Enable signal (button & hotkey)
                              .n_reset_in(nVRES),        // Reset signal, used as internal ROM write enable (active-low)
                              .f_armed_out(f_armed),     // Registers are loaded and 
                              .n_rom_ce_out(nROM_CE),    // Built-in ROM chip enable signal (active-low)
                              .n_cart_ce_out(nCART_CE),  // Passthrough chip enable signal (active-low)
                              .n_data_bus_en_out(nDATA_BUS_OE),
                              .data_io(VD)               // 16-bit console data bus
										);


// {ALTERA_MODULE_END} DO NOT REMOVE THIS LINE!
endmodule
