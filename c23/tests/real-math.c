// Compare binary64 outputs without a decimal round trip.
#include <stdio.h>
#include "../exact.c"

int main(void) {
    double pair[2];
    while (fread(pair,sizeof pair,1,stdin)==1) {
        double x=pair[0],y=pair[1];
        double values[]={real_sqrt(x),real_cbrt(x),real_atan2(x,y),
                         real_exp(x),real_log(x),real_pow(x,y)};
        if (fwrite(values,sizeof values,1,stdout)!=1) return 1;
    }
    return ferror(stdin)!=0;
}
