/* Native LZO block filter for inspect_package.js. Build with liblzo2. */
#include <lzo/lzo1x.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    size_t n = strtoul(argv[1], NULL, 10);
    lzo_uint out_size = strtoul(argv[2], NULL, 10);
    unsigned char *in = malloc(n), *out = malloc(out_size);
    if (!in || !out || fread(in, 1, n, stdin) != n) return 2;
    int result = lzo1x_decompress_safe(in, n, out, &out_size, NULL);
    if (result == LZO_E_OK && fwrite(out, 1, out_size, stdout) != out_size) result = -1;
    free(in); free(out);
    return result == LZO_E_OK ? 0 : 1;
}