module x2x_acc_tb
   #(
        parameter BASE_ADDR       = 32'h40001100,
        parameter SHARES          = 2           , // do not change
        parameter MEM_SIZE        = 16384
    )();

`include "x2x_acc.vh"
    
localparam CLOCK_PERIOD = 10;



// Clock and reset signals
reg clk;
reg rst_n;

// Wishbone signals
reg wb_cyc_i;
reg wb_stb_i;
reg wb_we_i;
reg [31:0] wb_adr_i;
reg [31:0] wb_dat_i;
reg [3:0] wb_sel_i;
wire wb_stall_o;
wire wb_ack_o;
wire [31:0] wb_dat_o;
wire wb_err_o;
reg wb_rst_i;

// DMA signals
wire        dma_cyc_i  [SHARES-1:0];
wire        dma_stb_i  [SHARES-1:0];
wire        dma_we_i   [SHARES-1:0];
wire [31:0] dma_adr_i  [SHARES-1:0];
wire [31:0] dma_dat_i  [SHARES-1:0];
wire [3 :0] dma_sel_i  [SHARES-1:0];
reg         dma_stall_o[SHARES-1:0];
reg         dma_ack_o  [SHARES-1:0];
reg  [31:0] dma_dat_o  [SHARES-1:0];
reg         dma_err_o  [SHARES-1:0];
wire        dma_rst_i  [SHARES-1:0];

// tb signals
reg [31:0] read_data;
reg [31:0] write_data;
reg [31:0] mem [0:MEM_SIZE-1]; // 4KB memory
reg [31:0] temp;
reg [31:0] temp1;
reg flag;

// Test Case 9: A2B_AddConst
localparam DIL_Q  = 8380417;
localparam BOUND  = 131000;
localparam N_COEF = 32;
localparam [31:0] DELTA = (32'hffffffff ^ (2*BOUND - 1)) + 1; // delta = -(2*BOUND - 1)
reg [31:0] a_coef  [0:N_COEF-1];
reg [31:0] a_prime [0:N_COEF-1];
reg [31:0] t_exp;
reg        r_exp;

// Test Case 10: chknorm latency, old vs new flow
localparam LAT_N       = 256;                                 // N coefficients per polynomial
localparam LAT_BOUND   = 524092;                              // GAMMA1 - BETA (DILITHIUM_MODE 3)
localparam [31:0] LAT_B2    = 2*LAT_BOUND - 1;
localparam [31:0] LAT_DELTA = (32'hffffffff ^ LAT_B2) + 1;    // delta = -(2B - 1)
localparam NTT_SUB_CYC = LAT_N;                               // NTT-lite sub_const approx: 1 cycle per subtraction
reg [31:0] lat_a  [0:LAT_N-1];
reg [31:0] lat_ap [0:LAT_N-1];
reg        lat_r  [0:LAT_N-1];
integer    cyc_cnt, t0;
integer    cyc_new, cyc_a2bq, cyc_b2a2k, cyc_a2b2k;
integer    n_err_new, n_err_old;

initial cyc_cnt = 0;
always @(posedge clk) cyc_cnt <= cyc_cnt + 1;                 // free-running cycle counter


// Clock generation
initial begin
    clk = 0;
    forever #(CLOCK_PERIOD / 2) clk = ~clk; // 100MHz clock
end

// Reset generation
initial begin
    rst_n = 0;
    #20 rst_n = 1;
end



// Instantiate the x2x_acc_top module
x2x_acc_top #(
    .BASE_ADDR(BASE_ADDR)
) uut (
    .wb_cyc_i(wb_cyc_i),
    .wb_stb_i(wb_stb_i),
    .wb_we_i(wb_we_i),
    .wb_adr_i(wb_adr_i),
    .wb_dat_i(wb_dat_i),
    .wb_sel_i(wb_sel_i),
    .wb_stall_o(wb_stall_o),
    .wb_ack_o(wb_ack_o),
    .wb_dat_o(wb_dat_o),
    .wb_err_o(wb_err_o),
    .wb_rst_i(!rst_n),
    .wb_clk_i(clk),
    .dma_cyc_i(dma_cyc_i),
    .dma_stb_i(dma_stb_i),
    .dma_we_i(dma_we_i),
    .dma_adr_i(dma_adr_i),
    .dma_dat_i(dma_dat_i),
    .dma_sel_i(dma_sel_i),
    .dma_stall_o(dma_stall_o),
    .dma_ack_o(dma_ack_o),
    .dma_dat_o(dma_dat_o),
    .dma_err_o(dma_err_o),
    .dma_rst_i(dma_rst_i)
);

always @(posedge clk) begin
    if (dma_stb_i[0] && !dma_we_i[0]  && !dma_we_i[1]) begin
        dma_dat_o[0] <= mem[dma_adr_i[0]];
        dma_dat_o[1] <= 0;
    end
    else if (dma_stb_i[1] && !dma_we_i[0]  && !dma_we_i[1]) begin
        dma_dat_o[0] <= 0;
        dma_dat_o[1] <= mem[dma_adr_i[1]];
    end
    else begin
        dma_dat_o[0] <= 0;
        dma_dat_o[1] <= 0;
    end
end

always @(posedge clk) begin
    if (!rst_n) begin
        for (int i = 0; i < MEM_SIZE; i = i + 1) begin
            mem[i] <= 0;
        end
    end
    else if (dma_we_i[0]) begin
        mem[dma_adr_i[0]] <= dma_dat_i[0];
    end
    else if (dma_we_i[1]) begin
        mem[dma_adr_i[1]] <= dma_dat_i[1];
    end
end    

task wb_write(input [31:0] address, input [31:0] data);
begin
    @(posedge clk);
    wb_cyc_i = 1;
    wb_stb_i = 1;
    wb_we_i = 1;
    wb_adr_i = address;
    wb_dat_i = data;
    @(posedge clk);
    wb_cyc_i = 0;
    wb_stb_i = 0;
    wb_we_i = 0;
end
endtask


task wb_read(input [31:0] address, output [31:0] read_data);
begin
    @(posedge clk);
    wb_cyc_i = 1;
    wb_stb_i = 1;
    wb_we_i = 0;
    wb_adr_i = address;
    @(posedge clk);
    read_data = wb_dat_o;
    wb_cyc_i = 0;
    wb_stb_i = 0;
end
endtask


// set pointers/len/modulus, START, poll DONE (like x2x_core); returns START -> DONE cycles
task x2x_run(input [31:0] din0, input [31:0] din1, input [31:0] dout0, input [31:0] dout1, input [31:0] modulus, input [31:0] ctrl_word, output integer cycles);
begin
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, din0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, din1);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, dout0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, dout1);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, LAT_N);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, modulus);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, ctrl_word);
    t0 = cyc_cnt;
    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    cycles = cyc_cnt - t0;
end
endtask

// Testbench logic
initial begin
    // Initialize Wishbone signals
    wb_cyc_i = 0;
    wb_stb_i = 0;
    wb_we_i = 0;
    wb_adr_i = 0;
    wb_dat_i = 0;
    wb_sel_i = 4'b1111;
    wb_rst_i = 0;

    // Wait for reset deassertion
    @(posedge rst_n);
    @(posedge clk);

    $display("Loading seed");
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.SEED_ADDR_LOW, 32'hdeadbeef);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.SEED_ADDR_HIGH, 32'hdeadbeef);
    for (int i = 0; i < 50; i = i + 1) begin
        @(posedge clk);
    end


    $display("Test Case 9a: A2B_AddConst (prime, bit 18)");

    for (int k = 0; k < N_COEF; k = k + 1) begin
        case (k)                                   // boundary cases first
            0: a_coef[k] = 0;
            1: a_coef[k] = BOUND - 1;              // r = 1
            2: a_coef[k] = BOUND;                  // r = 0
            3: a_coef[k] = (DIL_Q - 1) / 2;        // r = 0
            4: a_coef[k] = DIL_Q - BOUND;          // r = 0
            5: a_coef[k] = DIL_Q - BOUND + 1;      // r = 1
            6: a_coef[k] = DIL_Q - 1;              // r = 1
            default: a_coef[k] = $urandom() % DIL_Q;
        endcase
        a_prime[k] = (a_coef[k] + BOUND - 1) % DIL_Q;                              // Alg.1 L1 (unmasked reference)
        mem[1024 + 4*k] = $urandom() % DIL_Q;                                      // A0
        mem[1152 + 4*k] = (a_prime[k] + DIL_Q - mem[1024 + 4*k]) % DIL_Q;          // A1, A0 + A1 = a' mod q
    end

    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 1024);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 1152);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 1280);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 1408);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, N_COEF);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, DIL_Q);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.ADDCONST_ADDR, DELTA);

    write_data = (`X2X_DATA_TYPE_PRIME << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_A2B << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (5'd23 << uut.x2x_acc_ctrl_inst.CTRL_MOD_SIZE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_ADDCONST_BIT) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int k = 0; k < N_COEF; k = k + 1) begin
        temp  = mem[1280 + 4*k] ^ mem[1408 + 4*k];                                  // B0 ^ B1
        t_exp = a_prime[k] + DELTA;                                                 // a' + delta mod 2^32
        r_exp = (a_coef[k] < BOUND) || (a_coef[k] > DIL_Q - BOUND);                 // |a| < BOUND
        if (k < 7)
            $display("[%0d] a=%0d a'=%0d t=%h r=%0b (exp r=%0b)", k, a_coef[k], a_prime[k], temp, temp[31], r_exp);
        if ((temp != t_exp) || (temp[31] != r_exp)) begin
            $display("Test failed at coef %0d. Computed %h, Expected %h", k, temp, t_exp);
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 9a passed");
    end
    else begin
        $display("Test Case 9a failed");
        $stop;
    end

//-----------------------------------------------------------------------------------------------//

    $display("Test Case 9b: A2B_q, same inputs, bit 18 = 0 (old path)");

    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 1536);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 1664);

    write_data = (`X2X_DATA_TYPE_PRIME << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_A2B << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (5'd23 << uut.x2x_acc_ctrl_inst.CTRL_MOD_SIZE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int k = 0; k < N_COEF; k = k + 1) begin
        temp = mem[1536 + 4*k] ^ mem[1664 + 4*k];
        if (temp != a_prime[k]) begin
            $display("Test failed at coef %0d. Computed %h, Expected %h", k, temp, a_prime[k]);
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 9b passed");
    end
    else begin
        $display("Test Case 9b failed");
        $stop;
    end

//-----------------------------------------------------------------------------------------------//

    $display("Test Case 10: chknorm latency old vs new (N=%0d, B=%0d)", LAT_N, LAT_BOUND);

    // same input for both flows: arithmetic shares of a' = a + (B-1) mod q
    for (int k = 0; k < LAT_N; k = k + 1) begin
        case (k)
            0: lat_a[k] = 0;
            1: lat_a[k] = LAT_BOUND - 1;               // r = 1
            2: lat_a[k] = LAT_BOUND;                   // r = 0
            3: lat_a[k] = (DIL_Q - 1) / 2;             // r = 0
            4: lat_a[k] = DIL_Q - LAT_BOUND;           // r = 0
            5: lat_a[k] = DIL_Q - LAT_BOUND + 1;       // r = 1
            6: lat_a[k] = DIL_Q - 1;                   // r = 1
            default: lat_a[k] = $urandom() % DIL_Q;
        endcase
        lat_ap[k] = (lat_a[k] + LAT_BOUND - 1) % DIL_Q;
        lat_r[k]  = (lat_a[k] < LAT_BOUND) || (lat_a[k] > DIL_Q - LAT_BOUND);
        mem[4*k]        = $urandom() % DIL_Q;                                   // A0
        mem[1024 + 4*k] = (lat_ap[k] + DIL_Q - mem[4*k]) % DIL_Q;               // A1
    end

    // NEW: 1 x A2B_AddConst
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.ADDCONST_ADDR, LAT_DELTA);
    x2x_run(0, 1024, 2048, 3072, DIL_Q,
            (`X2X_DATA_TYPE_PRIME << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_A2B << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (5'd23 << uut.x2x_acc_ctrl_inst.CTRL_MOD_SIZE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_ADDCONST_BIT) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT),
            cyc_new);

    // OLD 1) A2B_q
    x2x_run(0, 1024, 4096, 5120, DIL_Q,
            (`X2X_DATA_TYPE_PRIME << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_A2B << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (5'd23 << uut.x2x_acc_ctrl_inst.CTRL_MOD_SIZE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT),
            cyc_a2bq);

    // OLD 2) B2A_2k mod 2^24
    x2x_run(4096, 5120, 6144, 7168, 32'h00ffffff,
            (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_B2A << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT),
            cyc_b2a2k);

    // OLD 3) NTT-lite sub_const on share 1: done here in the testbench, timed as NTT_SUB_CYC
    for (int k = 0; k < LAT_N; k = k + 1) begin
        mem[7168 + 4*k] = (mem[7168 + 4*k] - LAT_B2) & 32'h00ffffff;
    end
    repeat (NTT_SUB_CYC) @(posedge clk);

    // OLD 4) A2B_2k mod 2^24
    x2x_run(6144, 7168, 8192, 9216, 32'h00ffffff,
            (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_A2B << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT),
            cyc_a2b2k);

    // correctness: both flows must give the same sign bit r
    n_err_new = 0;
    n_err_old = 0;
    for (int k = 0; k < LAT_N; k = k + 1) begin
        temp  = mem[2048 + 4*k] ^ mem[3072 + 4*k];                               // new: sign at bit 31
        if ((temp != (lat_ap[k] + LAT_DELTA)) || (temp[31] != lat_r[k])) begin
            if (n_err_new < 5) $display("NEW fail coef %0d: got %h exp %h", k, temp, lat_ap[k] + LAT_DELTA);
            n_err_new = n_err_new + 1;
        end
        temp1 = (mem[8192 + 4*k] ^ mem[9216 + 4*k]) & 32'h00ffffff;              // old: sign at bit 23
        if ((temp1 != ((lat_ap[k] - LAT_B2) & 32'h00ffffff)) || (temp1[23] != lat_r[k])) begin
            if (n_err_old < 5) $display("OLD fail coef %0d: got %h exp %h", k, temp1, (lat_ap[k] - LAT_B2) & 32'h00ffffff);
            n_err_old = n_err_old + 1;
        end
    end

    $display("LAT NEW  A2B_AddConst        : %0d cycles, errors %0d", cyc_new, n_err_new);
    $display("LAT OLD  A2B_q               : %0d cycles", cyc_a2bq);
    $display("LAT OLD  B2A_2k              : %0d cycles", cyc_b2a2k);
    $display("LAT OLD  NTT sub_const (est) : %0d cycles", NTT_SUB_CYC);
    $display("LAT OLD  A2B_2k              : %0d cycles", cyc_a2b2k);
    $display("LAT OLD  total               : %0d cycles, errors %0d", cyc_a2bq + cyc_b2a2k + NTT_SUB_CYC + cyc_a2b2k, n_err_old);
    $display("LAT speedup                  : %0d -> %0d cycles (x%0.2f)", cyc_a2bq + cyc_b2a2k + NTT_SUB_CYC + cyc_a2b2k, cyc_new, (cyc_a2bq + cyc_b2a2k + NTT_SUB_CYC + cyc_a2b2k) * 1.0 / cyc_new);
    if ((n_err_new == 0) && (n_err_old == 0)) begin
        $display("Test Case 10 passed");
    end
    else begin
        $display("Test Case 10 failed");
        $stop;
    end

//-----------------------------------------------------------------------------------------------//


    $display("Test Case 1: B2A_2k");

    for (int i = 0; i < 64; i = i + 4) begin
        mem[i ] = $urandom() & 32'h00ffffff;
        mem[i + 64] = $urandom() & 32'h00ffffff;
    end


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 64);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 128);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 192);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 32'd16);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'h00ffffff);



    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_B2A << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 64; i = i + 4) begin
        temp = (mem[i + 128] + mem[i + 192]) & 32'h00ffffff;
        $display("mem[%0d] ^ mem[%0d] = %h", i + 128, i + 192, temp);
        if (temp != (mem[i] ^ mem[i + 64])) begin
            $display("Test failed at word %d. Computed %h, Expected %h ", i, temp, (mem[i] ^ mem[i + 64]));
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 1 passed");
    end
    else begin
        $display("Test Case 1 failed");
        $stop;
    end
    $stop;


//-----------------------------------------------------------------------------------------------//



    $display("Test Case 2: B2A_2k large input");

    for (int i = 0; i < 128; i = i + 4) begin
        mem[i ] = $urandom() & 32'h00ffffff;
        mem[i + 128] = $urandom() & 32'h00ffffff;
    end


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 128);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 256);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 384);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 32'd32);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'h00ffffff);



    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_B2A << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 128; i = i + 4) begin
        temp = (mem[i + 256] + mem[i + 384]) & 32'h00ffffff;
        $display("mem[%0d] ^ mem[%0d] = %h", i + 256, i + 384, temp);
        if (temp != (mem[i] ^ mem[i + 128])) begin
            $display("Test failed at word %d. Computed %h, Expected %h ", i, temp, (mem[i] ^ mem[i + 128]));
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 2 passed");
    end
    else begin
        $display("Test Case 2 failed");
        $stop;
    end



//-----------------------------------------------------------------------------------------------//



    $display("Test Case 3: Share Mode B large input");

    for (int i = 0; i < 128; i = i + 4) begin
        mem[i ] = $urandom() & 32'h00ffffff;
        mem[i + 128] = 0;//$urandom() & 32'h00ffffff;
    end


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 256);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 384);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 32'd32);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'h00ffffff);



    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_B2A << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_SHARE_MODE_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 128; i = i + 4) begin
        temp = (mem[i + 256] + mem[i + 384]) & 32'h00ffffff;
        $display("mem[%0d] ^ mem[%0d] = %h", i + 256, i + 384, temp);
        if (temp != (mem[i])) begin
            $display("Test failed at word %d. Computed %h, Expected %h ", i, temp, (mem[i]));
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 3 passed");
    end
    else begin
        $display("Test Case 3 failed");
        $stop;
    end



//-----------------------------------------------------------------------------------------------//


    $display("Test Case 4: B Ref");

    for (int i = 0; i < 64; i = i + 4) begin
        mem[i     ] = $urandom() & 32'h00ffffff;
        mem[i + 64] = $urandom() & 32'h00ffffff;
    end


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 64);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 128);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 192);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 32'd16);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'h00ffffff);



    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REF << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 64; i = i + 4) begin
        temp = (mem[i + 128] ^ mem[i + 192]);
        $display("mem[%0d] ^ mem[%0d] = %h", i + 128, i + 192, temp);
        if (temp != (mem[i] ^ mem[i + 64])) begin
            $display("Test failed at word %d. Computed %h, Expected %h ", i, temp, (mem[i] ^ mem[i + 64]));
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 4 passed");
    end
    else begin
        $display("Test Case 4 failed");
        $stop;
    end

//-----------------------------------------------------------------------------------------------//

    $display("Test Case 5: PRNG");


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 128);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 192);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 32'd16);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'h00ffffff);

    for (int i = 0; i < uut.x2x_acc_fsm_inst.BURST_LEN; i = i + 1) begin
        uut.x2x_acc_fsm_inst.shares[SHARES-1][i] = 0;
    end

    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_POW2 << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CMD_PRNG << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 64; i = i + 4) begin
        temp = mem[i + 192];
        $display("mem[%0d] = %h", i + 192, temp);
        if (temp == 0) begin
            $display("Test failed at word %d. Computed %h, Expected non-zero ", i, temp);
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 5 passed");
    end
    else begin
        $display("Test Case 5 failed");
        $stop;
    end

//-----------------------------------------------------------------------------------------------//



    $display("Test Case 6: B2A_q dual");

    for (int i = 0; i < 128; i = i + 4) begin
        temp  = $urandom() % 32'd3329;
        temp1 = $urandom() % 32'd3329;
        mem[i][15: 0] = $urandom() & 16'hffff;
        mem[i][31:16] = $urandom() & 16'hffff;
        mem[i + 128][15: 0] = temp [15: 0] ^ mem[i][15: 0];
        mem[i + 128][31:16] = temp1[31:16] ^ mem[i][31:16];
    end


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 128);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 256);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 384);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 32'd32);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'd3329);



    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_PRIME << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_B2A << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_X2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_DUAL_MODE_BIT) | (5'd12 << uut.x2x_acc_ctrl_inst.CTRL_MOD_SIZE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 128; i = i + 4) begin
        temp  = (mem[i + 256][15:0] + mem[i + 384][15:0]) % 32'd3329;
        temp1 = (mem[i      ][15:0] ^ mem[i + 128][15:0]);
        $display("mem[%0d] ^ mem[%0d] = %h", i + 256, i + 384, temp);
        if (temp != temp1) begin
            $display("Test failed at word %d - LOW. Computed %h, Expected %h ", i, temp, temp1);
            flag = 0;
        end
        temp  = (mem[i + 256][31:16] + mem[i + 384][31:16]) % 32'd3329;
        temp1 = (mem[i      ][31:16] ^ mem[i + 128][31:16]);
        $display("mem[%0d] ^ mem[%0d] = %h", i + 256, i + 384, temp);
        if (temp != temp1) begin
            $display("Test failed at word %d - HIGH. Computed %h, Expected %h ", i, temp, temp1);
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 6 passed");
    end
    else begin
        $display("Test Case 6 failed");
        $stop;
    end



//-----------------------------------------------------------------------------------------------//


    $display("Test Case 7: B2A_q dual one-bit");

    for (int i = 0; i < 32; i = i + 4) begin
        mem[i     ] = $urandom();
        mem[i + 32] = $urandom();
    end


    // Perform write operations using the function
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START, 0);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DIN_PTR_ADDR_START + 4, 32);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START, 256);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DOUT_PTR_ADDR_START + 4, 768);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.DATA_LEN_ADDR, 16'd256);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.MODULUS_ADDR, 32'd3329);



    $display("Starting Op");

    // Read control register using the function
    wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    $display("Control Register: %h", read_data);

    write_data = (`X2X_DATA_TYPE_PRIME << uut.x2x_acc_ctrl_inst.CTRL_DATA_TYPE_BIT) | (`X2X_CONV_MODE_B2A << uut.x2x_acc_ctrl_inst.CTRL_CONV_MODE_BIT) | (`X2X_CMD_REFX2X << uut.x2x_acc_ctrl_inst.CTRL_OPCODE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_DUAL_MODE_BIT) | (5'd12 << uut.x2x_acc_ctrl_inst.CTRL_MOD_SIZE_LSB) | (1'b1 << uut.x2x_acc_ctrl_inst.CTRL_ONE_BIT_MODE_BIT) | (1'b0 << uut.x2x_acc_ctrl_inst.CTRL_LOG_STRIDE_LSB) |(1'b1 << uut.x2x_acc_ctrl_inst.CTRL_START_BIT);
    wb_write(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, write_data);

    do begin
        wb_read(uut.x2x_acc_ctrl_inst.BASE_ADDR + uut.x2x_acc_ctrl_inst.CTRL_ADDR, read_data);
    end while ((read_data & (1 << uut.x2x_acc_ctrl_inst.CTRL_DONE_BIT)) == 0);
    $display("Op done: Control Register: %h", read_data);

    flag = 1;
    for (int i = 0; i < 512; i = i + 4) begin
        temp  = (mem[i + 256][15:0] + mem[i + 768][15:0]) % 32'd3329;
        temp1 = (mem[(i >> 6) << 2][(((i & 8'h3f) >> 2) << 1)] ^ mem[32 + ((i >> 6) << 2)][(((i & 8'h3f) >> 2) << 1)]);
        $display("mem[%0d] ^ mem[%0d] = %h", i + 256, i + 768, temp);
        if (temp != temp1) begin
            $display("Test failed at word %d - LOW. Computed %h, Expected %h ", i, temp, temp1);
            flag = 0;
        end
        temp  = (mem[i + 256][31:16] + mem[i + 768][31:16]) % 32'd3329;
        temp1 = (mem[(i >> 6) << 2][(((i & 8'h3f) >> 2) << 1) + 1] ^ mem[32 + ((i >> 6) << 2)][(((i & 8'h3f) >> 2) << 1) + 1]);
        $display("mem[%0d] ^ mem[%0d] = %h", i + 256, i + 768, temp);
        if (temp != temp1) begin
            $display("Test failed at word %d - HIGH. Computed %h, Expected %h ", i, temp, temp1);
            flag = 0;
        end
    end
    if (flag) begin
        $display("Test Case 7 passed");
    end
    else begin
        $display("Test Case 7 failed");
        $stop;
    end



//-----------------------------------------------------------------------------------------------//

    // Finish simulation
    $display("Simulation finished");
    $finish;
end

endmodule


    