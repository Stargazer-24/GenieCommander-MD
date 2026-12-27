module RegTris8 #(parameter SIZE=8) (input clk, input en, input n_oe, input [SIZE-1:0] d, output [SIZE-1:0] q, output [7:0] q8tr);
   reg [SIZE-1:0] value;
   assign q = value;
   assign q8tr = (en & ~n_oe) ? {{(8-SIZE){1'b0}}, value } : 8'bZ;

   always @ (posedge clk) begin
      if (en)
         value <= d;
	end
endmodule

module RegTrisRst8 #(parameter SIZE=8) (input clk, input en, input n_oe, input n_reset, input [SIZE-1:0] d, output [SIZE-1:0] q, output [7:0] q8tr);
   reg [SIZE-1:0] value;
   assign q = value;
   assign q8tr = (en & ~n_oe) ? {{(8-SIZE){1'b0}}, value } : 8'bZ;

   always @ (posedge clk or negedge n_reset) begin
      if (~n_reset)
         value <= 0;
      else if (en)
         value <= d;
	end
endmodule

module RegTris16 (input clk_lo, input clk_hi, input en, input n_oe, input [15:0] d, output [15:0] q, output [15:0] q16tr);
   RegTris8 lo( .clk(clk_lo), .en(en), .n_oe(n_oe), .d(d[7:0]),  .q(q[7:0]),  .q8tr(q16tr[7:0]) );
   RegTris8 hi( .clk(clk_hi), .en(en), .n_oe(n_oe), .d(d[15:8]), .q(q[15:8]), .q8tr(q16tr[15:8]) );
endmodule

module RegTris8Ext16 #(parameter SIZE=8) (input clk, input en, input n_oe, input [SIZE-1:0] d, output [SIZE-1:0] q, output [15:0] q16tr);
   RegTris8 #(.SIZE(SIZE)) lo ( .clk(clk), .en(en), .n_oe(n_oe), .d(d), .q(q), .q8tr(q16tr[7:0]) );
   assign q16tr[15:8] = (en & ~n_oe) ? 8'b0 : 8'bZ;
endmodule
		
module GenieCommander #(parameter NUM_SLOTS = 5) (
                           input wire [21:1] address_in,
                           input wire n_cs_in,
                           input wire n_oe_in,
                           input wire n_uwr_in,
                           input wire n_lwr_in,
                           input wire enable_in,
                           input wire n_reset_in,
                           output wire f_armed_out,
                           output reg n_rom_ce_out,
                           output reg n_cart_ce_out,
                           output reg n_data_bus_en_out,
                           inout wire [15:0] data_io );
   wire f_map_registers;
   wire f_map_target;
   wire [NUM_SLOTS-1:0] fs_code_valid;
   wire f_fix_checksum;

   localparam REG_SIZE = NUM_SLOTS*3 + 3;
   localparam CHECKSUM_ADDR = 21'h18E;
	
   reg [REG_SIZE-1:0] reg_sel;
   wire [21:0] slot_addr[NUM_SLOTS-1:0];
	
   always @(*) begin
      reg_sel = 0; //Default - none of internal registers are selected
	
      if (n_oe_in & ~n_cs_in & (address_in == 0))
         reg_sel[0] = 1'b1; // Write to control register 0 is always allowed
      else if (f_armed_out) begin
         if (enable_in) begin
            if (f_fix_checksum & (address_in == (CHECKSUM_ADDR >> 1)))
               reg_sel[REG_SIZE-1] = 1'b1;
            else begin
               integer i;
               for (i = 0; i < NUM_SLOTS; i = i + 1) begin
                  if (fs_code_valid[i] & (address_in == slot_addr[i][21:1]))
                     reg_sel[(((i+1)*3) + 1)] = 1'b1; //4, 7, 10, ...
               end
            end
         end
      end else if (f_map_registers & (address_in[21:6] == 0))
         reg_sel = 1'b1 << address_in[5:1]; // Access (read or write) to internal registers
   end
	
   reg clk_lwr;
   reg clk_uwr;
   reg n_reg_oe;
	
   //Mode selection: when reset is asserted, cart is in programming mode, otherwise is in normal mode
   always @(*) begin
      if (n_reset_in) begin
         //Reset is inactive - normal operation
         clk_lwr = n_lwr_in;
         clk_uwr = n_uwr_in;
         if (reg_sel == 0) begin
            n_cart_ce_out = f_map_target ? n_cs_in : 1'b1;
            n_rom_ce_out = (f_armed_out | f_map_target) ?  1'b1 : n_cs_in;
            n_data_bus_en_out = 1'b1;
            n_reg_oe = 1'b1;
         end else begin
            //Internal registers access
            n_cart_ce_out = 1'b1;
            n_rom_ce_out = 1'b1;
            n_data_bus_en_out = n_cs_in;
            n_reg_oe = n_oe_in;
         end
      end else begin
         // Reset is active - all functions are disabled, only flash is directly readable/writeable
         n_cart_ce_out = 1'b1;
         n_rom_ce_out = n_cs_in;
         clk_lwr = 1'b1;
         clk_uwr = 1'b1;
         n_data_bus_en_out = 1'b1;
         n_reg_oe = 1'b1;
      end
   end
	
   //R0(hi,lo) - reg_sel[0] - address=0x00
   //R1(xx,lo) - reg_sel[1] - address=0x02
   
   //Slot #1 - flag 0=(0x01)
   //addr_hi(hi,xx) - reg_sel[2] - address=0x04
   //addr_lo(hi,lo) - reg_sel[3] - address=0x06
   //value (hi,lo)  - reg_sel[4] - address=0x08
   
   //Slot #n - flag (n-1)=(0x01 << (n-1))
   //addr_hi(hi,xx) - reg_sel[2 + (n-1)*3] - address=0x04 + (n-1)*6
   //addr_lo(hi,lo) - reg_sel[3 + (n-1)*3] - address=0x06 + (n-1)*6
   //value (hi,lo)  - reg_sel[4 + (n-1)*3] - address=0x08 + (n-1)*6
   
   //checksum - flag (n)=(0x01 << n)
   //value (hi,lo)  - reg_sel[2 + n*3] - address=0x04 + n*6
   
   // Control registers
   RegTrisRst8 #(.SIZE(3)) r0_hi_byte(
                              .clk(clk_uwr),
                              .en(reg_sel[0]),
                              .n_oe(n_reg_oe),
                              .n_reset(n_reset_in),
                              .d(data_io[10:8]),
                              .q({f_map_target, f_map_registers, f_armed_out}),
                              .q8tr(data_io[15:8])
                              );
   RegTris8 #(.SIZE(NUM_SLOTS+1)) r0_lo_byte(
                              .clk(clk_lwr),
                              .en(reg_sel[0]),
                              .n_oe(n_reg_oe),
                              .d(data_io[NUM_SLOTS:0]),
                              .q({f_fix_checksum, fs_code_valid}),
                              .q8tr(data_io[7:0])
                              );

   RegTris8Ext16 #(.SIZE(1)) r1(
                              .clk(clk_lwr),
                              .en(reg_sel[1]),
                              .n_oe(n_reg_oe),
                              .d(data_io[0]),
                              .q(),
                              .q16tr(data_io)
                              );

   genvar i;
   generate
      for (i = 0; i < NUM_SLOTS; i = i + 1) begin : Slot
         //32-bit slot address (big endian) Only lower [21:1] bits are used.
         RegTris8Ext16 #(.SIZE(6)) r_addr_hi_word(
                              .clk(clk_lwr),
                              .en(reg_sel[i*3+2]),
                              .n_oe(n_reg_oe),
                              .d(data_io[5:0]),
                              .q(slot_addr[i][21:16]),
                              .q16tr(data_io)
                              );								
         RegTris16 r_addr_lo_word(
                              .clk_lo(clk_lwr),
                              .clk_hi(clk_uwr),
                              .en(reg_sel[i*3+3]),
                              .n_oe(n_reg_oe),
                              .d(data_io),
                              .q(slot_addr[i][15:0]),
                              .q16tr(data_io)
                              );

         //16-bit slot value
         RegTris16 r_value_word(
                              .clk_lo(clk_lwr),
                              .clk_hi(clk_uwr),
                              .en(reg_sel[i*3+4]),
                              .n_oe(n_reg_oe),
                              .d(data_io),
                              .q(),
                              .q16tr(data_io)
                              );
      end
   endgenerate

   //16-bit checksum value (used as extra slot with fixed address 0x18E)
   RegTris16 r_checksum_word(
                              .clk_lo(clk_lwr),
                              .clk_hi(clk_uwr),
                              .en(reg_sel[REG_SIZE-1]),
                              .n_oe(n_reg_oe),
                              .d(data_io),
                              .q(),
                              .q16tr(data_io)
                              );

endmodule
