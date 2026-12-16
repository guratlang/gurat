int bytes(const unsigned char *text);
int list(char **texts);
int volatile_text(volatile char *text);
static inline int inline_function(void) { return 1; }
int no_parameters();
int __attribute__((ms_abi)) windows_function(void);
