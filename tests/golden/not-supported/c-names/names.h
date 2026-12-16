extern int counter;
typedef struct point {
  int x;
} point_t;
union number {
  int i;
};
enum color { red };
struct outer {
  enum { inner_red } color;
};
#define SQUARE(x) ((x) * (x))
struct both {
  int x;
};
long both(int x);
