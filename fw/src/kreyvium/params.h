#define PARAMS_H

#define KREYVIUM_KEY_WORDS     4
#define KREYVIUM_IV_WORDS      4
#define KREYVIUM_BLOCK_WORDS   16      // x2x works on multiples of 16 words
#define KREYVIUM_BUF_WORDS     128     // words processed with one x2x call, multiple of KREYVIUM_BLOCK_WORDS
