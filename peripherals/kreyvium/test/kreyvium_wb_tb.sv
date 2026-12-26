`timescale 1ns/1ps

// Simple test: load key/iv over Wishbone, compare the keystream with known vectors
module kreyvium_wb_tb;

localparam BASE_ADDR = 32'h1004_00C0;
localparam CTRL_ADDR = BASE_ADDR + 32'h00;
localparam DATA_ADDR = BASE_ADDR + 32'h04;
localparam KEY_ADDR  = BASE_ADDR + 32'h10;
localparam IV_ADDR   = BASE_ADDR + 32'h20;

localparam CTRL_START = 32'h1;
localparam CTRL_NEXT  = 32'h2;

localparam NUM_VECTORS = 4;

// Same vectors as fw/test/kreyvium_test (first 4 keystream words)
localparam [127:0] KEY [0:NUM_VECTORS-1] = '{
    128'h55555555_55555555_55555555_55555555,
    128'h00000000_00000000_00000000_00000000,
    128'h80000000_00000000_00000000_00000000,
    128'hfb7c2360_72de2f0a_dd2835f2_bce8a792
};
localparam [127:0] IV [0:NUM_VECTORS-1] = '{
    128'h11111111_11111111_11111111_11111111,
    128'h00000000_00000000_00000000_00000000,
    128'h00000000_00000000_00000000_00000000,
    128'hd526ca59_e0165638_8d727223_e4727ace
};
localparam [127:0] EXP_KS [0:NUM_VECTORS-1] = '{
    128'h89a3b700_d9462fdf_01adbf06_cbc7588c,
    128'h643b8f2f_3df09844_1fadcaf4_a7217319,
    128'h6fd12b95_21665640_3450701c_3499aa8e,
    128'h850adbea_80ee4b32_98b1aa67_450f9235
};

reg         clk = 1'b0;
reg         rst = 1'b1;
reg         cyc = 1'b0;
reg         stb = 1'b0;
reg         we  = 1'b0;
reg  [31:0] adr = 32'd0;
reg  [31:0] wdata = 32'd0;
wire [31:0] rdata;
wire        stall, ack, err;

reg [31:0]  data;
reg [127:0] ks;
integer     errors = 0;

always #5 clk = ~clk;

kreyvium_wb #(
    .BASE_ADDR(BASE_ADDR)
) dut (
    .wb_cyc_i  (cyc    ),
    .wb_stb_i  (stb    ),
    .wb_we_i   (we     ),
    .wb_adr_i  (adr    ),
    .wb_dat_i  (wdata  ),
    .wb_sel_i  (4'b1111),
    .wb_stall_o(stall  ),
    .wb_ack_o  (ack    ),
    .wb_dat_o  (rdata  ),
    .wb_err_o  (err    ),
    .wb_rst_i  (rst    ),
    .wb_clk_i  (clk    )
);

// Signals are driven and sampled on the falling edge; ack comes one cycle after the request
task wb_access(input we_t, input [31:0] adr_t, input [31:0] wdata_t, output [31:0] rdata_t);
    cyc = 1'b1; stb = 1'b1; we = we_t; adr = adr_t; wdata = wdata_t;
    @(negedge clk);
    if (!ack || err) begin
        $display("ERROR: bad response at address %h (ack=%b err=%b)", adr_t, ack, err);
        errors = errors + 1;
    end
    rdata_t = rdata;
    cyc = 1'b0; stb = 1'b0; we = 1'b0;
    @(negedge clk);
endtask

task wb_write(input [31:0] adr_t, input [31:0] wdata_t);
    reg [31:0] unused;
    wb_access(1'b1, adr_t, wdata_t, unused);
endtask

task wb_read(input [31:0] adr_t, output [31:0] rdata_t);
    wb_access(1'b0, adr_t, 32'd0, rdata_t);
endtask

initial begin
    repeat (3) @(negedge clk);
    rst = 1'b0;
    @(negedge clk);

    for (int v = 0; v < NUM_VECTORS; v++) begin
        // word 0 holds the most significant 32 bits
        for (int i = 0; i < 4; i++) begin
            wb_write(KEY_ADDR + 4*i, KEY[v][127-32*i -: 32]);
            wb_write(IV_ADDR  + 4*i, IV [v][127-32*i -: 32]);
        end

        wb_write(CTRL_ADDR, CTRL_START);
        do wb_read(CTRL_ADDR, data); while (!data[31]);   // wait for VALID

        for (int i = 0; i < 4; i++) begin
            wb_read(DATA_ADDR, data);
            ks[127-32*i -: 32] = data;
            wb_write(CTRL_ADDR, CTRL_NEXT);
        end

        if (ks === EXP_KS[v]) begin
            $display("Vector %0d: PASS", v);
        end else begin
            $display("Vector %0d: FAIL  got %h, expected %h", v, ks, EXP_KS[v]);
            errors = errors + 1;
        end
    end

    if (errors == 0) $display("ALL TESTS PASSED");
    else             $display("TEST FAILED (%0d errors)", errors);
    $finish;
end

// Timeout
initial begin
    #100000;
    $display("TEST FAILED (timeout)");
    $finish;
end

endmodule
