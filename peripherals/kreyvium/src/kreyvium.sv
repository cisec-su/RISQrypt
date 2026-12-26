////////////////////////////////////////////////////////////////
// Author    : Ahmet MALAL
// Project   : SystemVerilog Implementation of Kreyvium Algorithm
// Date      : 01.12.2026
// File      : kreyvium.sv
////////////////////////////////////////////////////////////////

// Kreyvium stream cipher (Canteaut et al., FSE 2016) - SystemVerilog RTL
//
// WIDTH keystream bits per clock (1 <= WIDTH <= 64). WIDTH rounds are
// unrolled in one cycle. A bit produced in a round is first used again 66
// rounds later, so for WIDTH <= 64 the unrolled rounds are independent and
// the logic depth stays that of a single round (only wider).
//
// Bit ordering is MSB-first, matching kreyvium.py: K0 = key[127],
// IV0 = iv[127], so the hex literal 128'h5555... means K = 0 1 0 1 ...
// The keystream word is MSB-first as well: ks_word[WIDTH-1] is the oldest
// bit, i.e. word n holds z_{n*WIDTH} ... z_{n*WIDTH+WIDTH-1} from MSB to LSB.
//
// Usage:
//   1. Drive key/iv and pulse `start` for one cycle (allowed at any time;
//      restarts the cipher).
//   2. `busy` is high during the 1152 warm-up rounds, which take
//      ceil(1152 / WIDTH) cycles. If WIDTH does not divide 1152, the last
//      warm-up cycle advances only the remaining 1152 mod WIDTH rounds.
//   3. Afterwards `ks_valid` is high and `ks_word` holds the current
//      keystream word. The cipher advances to the next word on every cycle
//      where ks_valid && ks_ready.

`timescale 1ns/1ps

module kreyvium
    #(
        parameter WIDTH = 64
    )
    (
        input              clk     ,
        input              rst_n   ,
        // ctrl
        input              start   ,
        input  [    127:0] key     ,
        input  [    127:0] iv      ,
        output             busy    ,
        // keystream
        output             ks_valid,
        output [WIDTH-1:0] ks_word ,
        input              ks_ready
    );

///////////////////////////// parameters ////////////////////////////////

localparam INIT_ROUNDS = 4 * 288;                                   // 1152
localparam REM         = INIT_ROUNDS % WIDTH;                       // rounds in last init cycle
localparam INIT_CYCLES = INIT_ROUNDS / WIDTH + ((REM != 0) ? 1 : 0);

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
wire        partial;

// state: s[0] .. s[287] correspond to s1 .. s288 in the paper.
reg  [0:287] s;
// K* and IV* registers: the MSB is the bit fed into the round
// (K*_0 / IV*_0 in the paper); they rotate left each round.
reg  [127:0] kstar;
reg  [127:0] ivstar;

// rounds: *_full = state after WIDTH rounds,
//         *_rem  = state after REM rounds (only used in the last init cycle)
reg  [  0:287]   s_full, s_rem, ts;
reg  [  127:0]   k_full, k_rem, tk;
reg  [  127:0]   v_full, v_rem, tv;
reg  [WIDTH-1:0] z_word;
reg              t1, t2, t3, t1n, t2n, t3n;

/////////////////////////////////////////////////////////////////////////




/////////////////////////// comb. assignments ///////////////////////////

assign last_init = (ctr_init == (INIT_CYCLES - 1));
assign partial   = (fsm_state == ST_INIT) && last_init && (REM != 0);

assign busy      = (fsm_state == ST_INIT);
assign ks_valid  = (fsm_state == ST_RUN);
assign ks_word   = z_word;

/////////////////////////////////////////////////////////////////////////




/////////////////////////// rounds //////////////////////////////////////

always @* begin
    ts     = s;
    tk     = kstar;
    tv     = ivstar;
    s_rem  = s;
    k_rem  = kstar;
    v_rem  = ivstar;
    z_word = {WIDTH{1'b0}};

    for (int i = 0; i < WIDTH; i = i + 1) begin
        t1 = ts[65]  ^ ts[92];
        t2 = ts[161] ^ ts[176];
        t3 = ts[242] ^ ts[287] ^ tk[127];

        z_word[WIDTH-1-i] = t1 ^ t2 ^ t3;

        t1n = t1 ^ (ts[90]  & ts[91])  ^ ts[170] ^ tv[127];
        t2n = t2 ^ (ts[174] & ts[175]) ^ ts[263];
        t3n = t3 ^ (ts[285] & ts[286]) ^ ts[68];

        ts = {t3n, ts[0:91], t1n, ts[93:175], t2n, ts[177:286]};
        tk = {tk[126:0], tk[127]};
        tv = {tv[126:0], tv[127]};

        if (i == (REM - 1)) begin
            s_rem = ts;
            k_rem = tk;
            v_rem = tv;
        end
    end

    s_full = ts;
    k_full = tk;
    v_full = tv;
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
        s      <= 288'd0;
        kstar  <= 128'd0;
        ivstar <= 128'd0;
    end
    else if (state_load) begin
        s      <= {key[127:35],         // s1..s93    = K0..K92
                   iv[127:44],          // s94..s177  = IV0..IV83
                   iv[43:0],            // s178..s221 = IV84..IV127
                   {66{1'b1}},          // s222..s287 = 1
                   1'b0};               // s288       = 0
        kstar  <= key;
        ivstar <= iv;
    end
    else if (state_adv) begin
        if (partial) begin
            s      <= s_rem;
            kstar  <= k_rem;
            ivstar <= v_rem;
        end
        else begin
            s      <= s_full;
            kstar  <= k_full;
            ivstar <= v_full;
        end
    end
end

/////////////////////////////////////////////////////////////////////////


endmodule
