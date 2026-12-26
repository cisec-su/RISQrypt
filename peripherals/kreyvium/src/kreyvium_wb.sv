module kreyvium_wb
    #(
        parameter BASE_ADDR = 32'h100400C0
    )
    (
        input             wb_cyc_i,
        input             wb_stb_i,
        input             wb_we_i,
        input      [31:0] wb_adr_i,
        input      [31:0] wb_dat_i,
        input      [ 3:0] wb_sel_i,
        output reg        wb_stall_o,
        output reg        wb_ack_o,
        output reg [31:0] wb_dat_o,
        output reg        wb_err_o,
        input             wb_rst_i,
        input             wb_clk_i
    );

// Register relative addresses
localparam CTRL_ADDR      = 8'h00;   // Offset for ctrl register
localparam DATA_ADDR      = 8'h04;   // Offset for keystream register
localparam KEY_ADDR_START = 8'h10;   // Offset for first key register
localparam IV_ADDR_START  = 8'h20;   // Offset for first iv register

// Bit-fields for ctrl register
localparam CTRL_START_BIT = 0;
localparam CTRL_NEXT_BIT  = 1;
localparam CTRL_BUSY_BIT  = 30;
localparam CTRL_VALID_BIT = 31;


wire clk, rst;
wire valid_access, re_int, we_int;
wire [31:0] addr;

reg  [31:0] key [3:0];
reg  [31:0] iv  [3:0];

wire start, next;
wire busy, ks_valid;
wire [31:0] ks_word;


assign clk = wb_clk_i;
assign rst = wb_rst_i;

assign valid_access = wb_sel_i == 4'b1111;
assign re_int = wb_cyc_i && wb_stb_i && !wb_we_i && valid_access;
assign we_int = wb_cyc_i && wb_stb_i &&  wb_we_i && valid_access;

assign addr  = wb_adr_i - BASE_ADDR;

// keystream advances with NEXT, not on read (loads can be repeated after an irq)
assign start = we_int && (addr == CTRL_ADDR) && wb_dat_i[CTRL_START_BIT];
assign next  = we_int && (addr == CTRL_ADDR) && wb_dat_i[CTRL_NEXT_BIT];


// Wishbone protocol handling
always @(posedge clk or posedge rst) begin
    if (rst) begin
        wb_ack_o   <= 1'b0;
        wb_err_o   <= 1'b0;
        wb_stall_o <= 1'b0;
    end else begin
        wb_stall_o <= 1'b0;

        if (re_int || we_int) begin
            wb_ack_o <= 1'b1;
            wb_err_o <= 1'b0;
        end
        else if (!valid_access && (wb_cyc_i && wb_stb_i)) begin
            wb_ack_o <= 1'b1;
            wb_err_o <= 1'b1;
        end
        else begin
            wb_ack_o <= 1'b0;
            wb_err_o <= 1'b0;
        end
    end
end


// (Write)
for (genvar i = 0; i < 4; i = i + 1) begin
    always @(posedge clk) begin
        if (rst) begin
            key[i] <= 32'd0;
        end else if (we_int && (addr == (KEY_ADDR_START + (i << 2)))) begin
            key[i] <= wb_dat_i;
        end
    end

    always @(posedge clk) begin
        if (rst) begin
            iv[i] <= 32'd0;
        end else if (we_int && (addr == (IV_ADDR_START + (i << 2)))) begin
            iv[i] <= wb_dat_i;
        end
    end
end


// (Read)
always @(posedge clk) begin
    if (rst) begin
        wb_dat_o <= 32'd0;
    end else begin
        wb_dat_o <= 32'd0;
        case (addr)
            CTRL_ADDR: begin
                wb_dat_o[CTRL_BUSY_BIT]  <= busy;
                wb_dat_o[CTRL_VALID_BIT] <= ks_valid;
            end
            DATA_ADDR   : wb_dat_o <= ks_word;
            default     : wb_dat_o <= 32'd0;
        endcase
    end
end


kreyvium #(
    .WIDTH(32)
) kreyvium_inst (
    .clk     (clk                             ),
    .rst_n   (~rst                            ),
    .start   (start                           ),
    .key     ({key[0], key[1], key[2], key[3]}),
    .iv      ({iv[0], iv[1], iv[2], iv[3]}    ),
    .busy    (busy                            ),
    .ks_valid(ks_valid                        ),
    .ks_word (ks_word                         ),
    .ks_ready(next                            )
);


endmodule
