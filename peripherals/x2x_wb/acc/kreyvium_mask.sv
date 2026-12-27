////////////////////////////////////////////////////////////////
// Author    : Ahmet MALAL
// Project   : SystemVerilog Implementation of Kreyvium Algorithm
// File      : kreyvium_mask.sv
////////////////////////////////////////////////////////////////

// First-order masked Kreyvium (Boolean masking, 2 shares, DOM-indep AND).
// Same interface style, bit ordering and keystream order as kreyvium.sv:
//   key  = key_s0 ^ key_s1       (K0 = key[127], see kreyvium.sv)
//   word = ks_s0  ^ ks_s1        (MSB-first, like ks_word)
//
// What is masked
//   * A, B, C (288-bit state) and K*: two shares each, never recombined.
//   * IV* and the IV/constant part of the initial state are public: they
//     are kept in share 0 only (share 1 of B and C starts at 0).
//   * Every XOR is computed share by share (no randomness).
//   * The 3 AND gates of each round use the DOM-indep gadget:
//         c0 = a0&b0 ^ [a0&b1 ^ r]      c1 = a1&b1 ^ [a1&b0 ^ r]
//     [ ] = register (mandatory, it stops glitches). One fresh bit r per
//     AND -> rnd needs 3*WIDTH fresh bits in every advancing cycle.
//
// Timing
//   The DOM register delays the new state bits by one cycle. This is free
//   for WIDTH <= 33: a bit produced in round t is first read in round
//   t + 66, and with one register stage the bits of a batch are ready
//   2*WIDTH rounds later (2*32 = 64 <= 66). So:
//     - 1152 warm-up rounds still take 1152/WIDTH cycles (36 for 32 bit),
//     - one keystream word per cycle, no stall.
//   The newest WIDTH bits of A, B and C live in the stage registers
//   (d*_q), the rest in rA, rB, rC. Taps never read the newest WIDTH bits.
//
// Restrictions: WIDTH <= 33 and 1152 % WIDTH == 0
//   (1, 2, 3, 4, 6, 8, 9, 12, 16, 18, 24, 32).
//
// Usage: as kreyvium.sv. Drive key_s0/key_s1/iv, pulse start, wait while
// busy, then read ks_s0/ks_s1 when ks_valid. A word is consumed on every
// cycle with ks_valid && ks_ready. Give fresh random bits on rnd in every
// cycle (they are used only when the cipher advances).

`timescale 1ns/1ps

module kreyvium_mask
    #(
        parameter WIDTH = 32
    )
    (
        input                clk     ,
        input                rst_n   ,
        // ctrl
        input                start   ,
        input  [      127:0] key_s0  ,  // key share 0
        input  [      127:0] key_s1  ,  // key share 1
        input  [      127:0] iv      ,  // public
        input  [3*WIDTH-1:0] rnd     ,  // fresh randomness, 3 bits per round
        output               busy    ,
        // keystream
        output               ks_valid,
        output [  WIDTH-1:0] ks_s0   ,  // keystream share 0
        output [  WIDTH-1:0] ks_s1   ,  // keystream share 1
        input                ks_ready
    );

///////////////////////////// input check ///////////////////////////////

if ((WIDTH < 1) || (WIDTH > 33) || (((4 * 288) % WIDTH) != 0)) begin
    WIDTH_MUST_BE_LE_33_AND_DIVIDE_1152();
end

/////////////////////////////////////////////////////////////////////////




///////////////////////////// parameters ////////////////////////////////

localparam W           = WIDTH;
localparam INIT_ROUNDS = 4 * 288;                   // 1152
localparam INIT_CYCLES = INIT_ROUNDS / W;

localparam LA          = 93  - W;                   // stored bits of A
localparam LB          = 84  - W;                   // stored bits of B
localparam LC          = 111 - W;                   // stored bits of C

localparam ST_IDLE     = 2'd0;
localparam ST_INIT     = 2'd1;
localparam ST_RUN      = 2'd2;

/////////////////////////////////////////////////////////////////////////




///////////////////////////// signals ///////////////////////////////////

// fsm
reg  [ 1:0] fsm_state, fsm_next_state;
reg  [10:0] ctr_init;
reg         ctr_init_rst, ctr_init_inc;
reg         state_load, state_adv;
wire        last_init;

// state: paper index s_k (1-based). At the start of a cycle:
//   A: s_1..s_93    -> newest W bits in dA*_q, s_(W+1)..s_93   in rA*[0:LA-1]
//   B: s_94..s_177  -> newest W bits in dB*_q, s_(94+W)..s_177 in rB*[0:LB-1]
//   C: s_178..s_288 -> newest W bits in dC*_q, s_(178+W)..s_288 in rC*[0:LC-1]
reg  [0:LA-1] rA0, rA1;
reg  [0:LB-1] rB0, rB1;
reg  [0:LC-1] rC0, rC1;
reg  [ 127:0] kstar0, kstar1;                       // masked, MSB = K*_0
reg  [ 127:0] ivstar;                               // public, MSB = IV*_0

// initial state, paper positions s_1..s_288 (same as kreyvium.sv)
wire [ 0:287] s_ld0;
wire [ 0:287] s_ld1;

// stage 1 (rounds): one entry per round of this cycle.
// Index j holds the bit that sits at position j (0 = newest) of the
// register it is written into:  A <- t3,  B <- t1,  C <- t2.
//   *_in0 / *_in1 : inner-domain part  (linear part ^ a_d & b_d)
//   *_cr0 / *_cr1 : cross-domain part  (a_d & b_(1-d) ^ r)
reg  [0:W-1]  dA_in0, dA_in1, dA_cr0, dA_cr1;
reg  [0:W-1]  dB_in0, dB_in1, dB_cr0, dB_cr1;
reg  [0:W-1]  dC_in0, dC_in1, dC_cr0, dC_cr1;
reg  [W-1:0]  z0, z1;
reg           l1_0, l1_1, l2_0, l2_1, l3_0, l3_1;   // linear parts per share
reg           a0, a1, b0, b1, r;                    // gadget inputs

// DOM stage registers (stage 1 of the previous cycle)
reg  [0:W-1]  dA_in0_q, dA_in1_q, dA_cr0_q, dA_cr1_q;
reg  [0:W-1]  dB_in0_q, dB_in1_q, dB_cr0_q, dB_cr1_q;
reg  [0:W-1]  dC_in0_q, dC_in1_q, dC_cr0_q, dC_cr1_q;

// stage 2: finish the gadgets -> newest W bits of A, B, C (per share)
wire [0:W-1]  nA0, nA1;
wire [0:W-1]  nB0, nB1;
wire [0:W-1]  nC0, nC1;

/////////////////////////////////////////////////////////////////////////




/////////////////////////// comb. assignments ///////////////////////////

assign last_init = (ctr_init == (INIT_CYCLES - 1));

assign s_ld0 = {key_s0[127:35], iv[127:44], iv[43:0], {66{1'b1}}, 1'b0};
assign s_ld1 = {key_s1[127:35], 84'd0,      44'd0,    66'd0,       1'b0};

assign nA0 = dA_in0_q ^ dA_cr0_q;
assign nA1 = dA_in1_q ^ dA_cr1_q;
assign nB0 = dB_in0_q ^ dB_cr0_q;
assign nB1 = dB_in1_q ^ dB_cr1_q;
assign nC0 = dC_in0_q ^ dC_cr0_q;
assign nC1 = dC_in1_q ^ dC_cr1_q;

assign busy     = (fsm_state == ST_INIT);
assign ks_valid = (fsm_state == ST_RUN);
assign ks_s0    = z0;
assign ks_s1    = z1;

/////////////////////////////////////////////////////////////////////////




/////////////////////////// stage 1 (rounds) ////////////////////////////

// Round i of this cycle reads s_k at stored index:
//   A: k-1-i-W     B: k-94-i-W     C: k-178-i-W
// (all indices are >= 0 for W <= 33, i.e. the newest W bits are never read)
always @* begin
    for (int i = 0; i < W; i = i + 1) begin
        // ---- linear parts, share by share (IV* only in share 0)
        l1_0 = rA0[65-i-W] ^ rA0[92-i-W];
        l1_1 = rA1[65-i-W] ^ rA1[92-i-W];
        l2_0 = rB0[68-i-W] ^ rB0[83-i-W];
        l2_1 = rB1[68-i-W] ^ rB1[83-i-W];
        l3_0 = rC0[65-i-W] ^ rC0[110-i-W] ^ kstar0[127-i];
        l3_1 = rC1[65-i-W] ^ rC1[110-i-W] ^ kstar1[127-i];

        z0[W-1-i] = l1_0 ^ l2_0 ^ l3_0;                 // keystream share 0
        z1[W-1-i] = l1_1 ^ l2_1 ^ l3_1;                 // keystream share 1

        l1_0 = l1_0 ^ rB0[77-i-W] ^ ivstar[127-i];      // + s171 + IV*_0
        l1_1 = l1_1 ^ rB1[77-i-W];                      // + s171
        l2_0 = l2_0 ^ rC0[86-i-W];                      // + s264
        l2_1 = l2_1 ^ rC1[86-i-W];
        l3_0 = l3_0 ^ rA0[68-i-W];                      // + s69
        l3_1 = l3_1 ^ rA1[68-i-W];

        // ---- t1: AND(s91, s92) -> written into B
        a0 = rA0[90-i-W];
        a1 = rA1[90-i-W];
        b0 = rA0[91-i-W];
        b1 = rA1[91-i-W];
        r  = rnd[i];
        dB_in0[W-1-i] = l1_0 ^ (a0 & b0);
        dB_in1[W-1-i] = l1_1 ^ (a1 & b1);
        dB_cr0[W-1-i] = (a0 & b1) ^ r;
        dB_cr1[W-1-i] = (a1 & b0) ^ r;

        // ---- t2: AND(s175, s176) -> written into C
        a0 = rB0[81-i-W];
        a1 = rB1[81-i-W];
        b0 = rB0[82-i-W];
        b1 = rB1[82-i-W];
        r  = rnd[W+i];
        dC_in0[W-1-i] = l2_0 ^ (a0 & b0);
        dC_in1[W-1-i] = l2_1 ^ (a1 & b1);
        dC_cr0[W-1-i] = (a0 & b1) ^ r;
        dC_cr1[W-1-i] = (a1 & b0) ^ r;

        // ---- t3: AND(s286, s287) -> written into A
        a0 = rC0[108-i-W];
        a1 = rC1[108-i-W];
        b0 = rC0[109-i-W];
        b1 = rC1[109-i-W];
        r  = rnd[2*W+i];
        dA_in0[W-1-i] = l3_0 ^ (a0 & b0);
        dA_in1[W-1-i] = l3_1 ^ (a1 & b1);
        dA_cr0[W-1-i] = (a0 & b1) ^ r;
        dA_cr1[W-1-i] = (a1 & b0) ^ r;
    end
end

/////////////////////////////////////////////////////////////////////////




/////////////////////////// fsm /////////////////////////////////////////

always @(posedge clk) begin
    if (!rst_n) begin
        fsm_state <= ST_IDLE;
    end
    else begin
        fsm_state <= fsm_next_state;
    end
end


always @* begin
    fsm_next_state = fsm_state;
    ctr_init_rst   = 1'b0;
    ctr_init_inc   = 1'b0;
    state_load     = 1'b0;
    state_adv      = 1'b0;

    if (start) begin
        state_load     = 1'b1;
        ctr_init_rst   = 1'b1;
        fsm_next_state = ST_INIT;
    end
    else begin
        case (fsm_state)
            ST_IDLE: begin
                fsm_next_state = ST_IDLE;
            end
            ST_INIT: begin
                state_adv    = 1'b1;
                ctr_init_inc = 1'b1;
                if (last_init) begin
                    fsm_next_state = ST_RUN;
                end
            end
            ST_RUN: begin
                state_adv = ks_ready;
            end
            default: begin
                fsm_next_state = ST_IDLE;
            end
        endcase
    end
end

/////////////////////////////////////////////////////////////////////////




/////////////////////////// sequential logic  ///////////////////////////

always @(posedge clk) begin
    if (!rst_n) begin
        ctr_init <= 11'd0;
    end
    else if (ctr_init_rst) begin
        ctr_init <= 11'd0;
    end
    else if (ctr_init_inc) begin
        ctr_init <= ctr_init + 11'd1;
    end
end


always @(posedge clk) begin
    if (!rst_n) begin
        {rA0, rA1, rB0, rB1, rC0, rC1}           <= {(2*(LA+LB+LC)){1'b0}};
        {kstar0, kstar1, ivstar}                 <= {384{1'b0}};
        {dA_in0_q, dA_in1_q, dA_cr0_q, dA_cr1_q} <= {(4*W){1'b0}};
        {dB_in0_q, dB_in1_q, dB_cr0_q, dB_cr1_q} <= {(4*W){1'b0}};
        {dC_in0_q, dC_in1_q, dC_cr0_q, dC_cr1_q} <= {(4*W){1'b0}};
    end
    else if (state_load) begin
        // older bits -> state registers
        rA0 <= s_ld0[W:92];
        rA1 <= s_ld1[W:92];
        rB0 <= s_ld0[93+W:176];
        rB1 <= s_ld1[93+W:176];
        rC0 <= s_ld0[177+W:287];
        rC1 <= s_ld1[177+W:287];
        // newest W bits -> stage registers (cross part 0, so n* = loaded bits)
        dA_in0_q <= s_ld0[0:W-1];
        dA_in1_q <= s_ld1[0:W-1];
        dB_in0_q <= s_ld0[93:92+W];
        dB_in1_q <= s_ld1[93:92+W];
        dC_in0_q <= s_ld0[177:176+W];
        dC_in1_q <= s_ld1[177:176+W];
        {dA_cr0_q, dA_cr1_q, dB_cr0_q, dB_cr1_q, dC_cr0_q, dC_cr1_q} <= {(6*W){1'b0}};
        kstar0 <= key_s0;
        kstar1 <= key_s1;
        ivstar <= iv;
    end
    else if (state_adv) begin
        // stage 2 result of the previous cycle enters the state
        rA0 <= {nA0, rA0[0:LA-1-W]};
        rA1 <= {nA1, rA1[0:LA-1-W]};
        rB0 <= {nB0, rB0[0:LB-1-W]};
        rB1 <= {nB1, rB1[0:LB-1-W]};
        rC0 <= {nC0, rC0[0:LC-1-W]};
        rC1 <= {nC1, rC1[0:LC-1-W]};
        // stage 1 of this cycle -> DOM registers
        dA_in0_q <= dA_in0;
        dA_in1_q <= dA_in1;
        dA_cr0_q <= dA_cr0;
        dA_cr1_q <= dA_cr1;
        dB_in0_q <= dB_in0;
        dB_in1_q <= dB_in1;
        dB_cr0_q <= dB_cr0;
        dB_cr1_q <= dB_cr1;
        dC_in0_q <= dC_in0;
        dC_in1_q <= dC_in1;
        dC_cr0_q <= dC_cr0;
        dC_cr1_q <= dC_cr1;
        // K*, IV* rotate by W rounds
        kstar0 <= {kstar0[127-W:0], kstar0[127:128-W]};
        kstar1 <= {kstar1[127-W:0], kstar1[127:128-W]};
        ivstar <= {ivstar[127-W:0], ivstar[127:128-W]};
    end
end

/////////////////////////////////////////////////////////////////////////


endmodule
