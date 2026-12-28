// Match the binary64 kernels in web/src/{exp,exp-kernel,log,pow,atan2}.js,
// derived from libm 0.2.16 and FreeBSD msun. See trig.h for the license.
/* Copyright (C) 2004 by Sun Microsystems, Inc. All rights reserved.
 * Permission to use, copy, modify, and distribute this software is
 * freely granted, provided that this notice is preserved. */

static unsigned real_high(double x) {
    return ((Binary64){.value=x}.bits>>32)&0x7fffffff;
}
static double real_set_high(double x,uint32_t high) {
    Binary64 b={.value=x};
    b.bits=(b.bits&0xffffffffu)|((uint64_t)high<<32);
    return b.value;
}
static double real_cut(double x) {
    Binary64 b={.value=x};
    b.bits&=0xffffffff00000000ull;
    return b.value;
}
[[maybe_unused]] static double real_sqrt(double x) { return __builtin_sqrt(x); }

// Six base-2^32 digits hold the cube of a 54-bit integer on all hosts,
// including Wasm32. Each accumulation fits exactly in a uint64_t.
static int compare_cube(uint64_t n,const uint32_t target[6]) {
    uint32_t a[2]={(uint32_t)n,(uint32_t)(n>>32)},square[4]={0},cube[6]={0};
    for (int k=0;k<2;++k) {
        uint32_t *out=k?cube:square;
        const uint32_t *src=k?square:a;
        int digits=k?4:2;
        for (int i=0;i<2;++i) {
            uint64_t carry=0;
            for (int j=0;j<digits;++j) {
                uint64_t v=(uint64_t)a[i]*src[j]+out[i+j]+carry;
                out[i+j]=(uint32_t)v;
                carry=v>>32;
            }
            out[i+digits]=(uint32_t)carry;
        }
    }
    for (int i=5;i>=0;--i) if (cube[i]!=target[i]) return cube[i]<target[i]?-1:1;
    return 0;
}
[[maybe_unused]] static double real_cbrt(double x) {
    if (x==0 || real_high(x)>=0x7ff00000) return x;
    double a=__builtin_fabs(x);
    bool sub=a<0x1p-1022;
    if (sub) a*=0x1p54;
    int e=(int)(real_high(a)>>20)-1075-(sub?54:0);
    int k=(e-107-(e<107?2:0))/3;
    unsigned shift=e-3*k-96;
    uint64_t m=((Binary64){.value=a}.bits&0xfffffffffffffull)|0x10000000000000ull;
    uint32_t target[6]={0,0,0,(uint32_t)(m<<shift),(uint32_t)(m>>(32-shift)),(uint32_t)(m>>(64-shift))};
    // The low bit distinguishes an exact midpoint from a truncated root.
    uint64_t n=1ull<<53;
    for (uint64_t bit=n>>1;bit;bit>>=1)
        if (compare_cube(n|bit,target)<=0) n|=bit;
    double rounded=(double)(2*n+(compare_cube(n,target)<0));
    return (x<0?-rounded:rounded)*trig_scale(k-1);
}

static double real_atan_positive(double t) {
    TRIG_FP
    unsigned h=real_high(t);
    if (h>=0x44100000) return 0x1.921fb54442d18p+0;
    if (h<0x3e400000) return t;
    double hi=0,lo=0;
    if (h>=0x3fdc0000) {
        if (h<0x3fe60000) {
            t=(2*t-1)/(2+t); hi=.4636476090008061; lo=2.2698777452961687e-17;
        } else if (h<0x3ff30000) {
            t=(t-1)/(t+1); hi=0x1.921fb54442d18p-1; lo=3.061616997868383e-17;
        } else if (h<0x40038000) {
            t=(t-1.5)/(1+1.5*t); hi=.982793723247329; lo=1.3903311031230998e-17;
        } else {
            t=-1/t; hi=0x1.921fb54442d18p+0; lo=6.123233995736766e-17;
        }
    }
    double z=t*t,w=z*z;
    double odd=z*(.3333333333333293+w*(.14285714272503466+w*(.09090887133436507+
        w*(.06661073137387531+w*(.049768779946159324+w*.016285820115365782)))));
    double even=w*(-.19999999999876483+w*(-.11111110405462356+w*(-.0769187620504483+
        w*(-.058335701337905735+w*-.036531572744216916))));
    double s=t*(odd+even);
    return hi ? hi-(s-lo-t) : t-s;
}
[[maybe_unused]] static double real_atan2(double y,double x) {
    TRIG_FP
    if (x!=x || y!=y) return __builtin_nan("");
    double p=0x1.921fb54442d18p+1;
    double sign=__builtin_signbit(y)?-1:1;
    bool neg=__builtin_signbit(x);
    if (!y) return neg?sign*p:y;
    if (!x) return sign*p/2;
    double ay=__builtin_fabs(y),ax=__builtin_fabs(x);
    if (ax>DBL_MAX) return ay>DBL_MAX ? (neg?sign*3*p/4:sign*p/4) : (neg?sign*p:sign*0.);
    unsigned a=real_high(x),b=real_high(y);
    if (a+0x4000000<b || ay>DBL_MAX) return sign*p/2;
    double z=neg && b+0x4000000<a ? 0 : real_atan_positive(ay/ax);
    return sign*(neg?p-(z-1.2246467991473532e-16):z);
}
static double real_exp_poly(double x) {
    TRIG_FP
    double z=x*x;
    return x-z*(.16666666666666602+z*(-.0027777777777015593+z*(.00006613756321437934+
        z*(-.0000016533902205465252+z*4.1381367970572385e-8))));
}
static double real_scale(double y,int k) {
    if (k>1023) return y*2*0x1p1023;
    if (k< -1022) return y*trig_scale(k+969)*0x1p-969;
    return y*trig_scale(k);
}
[[maybe_unused]] static double real_exp(double x) {
    TRIG_FP
    if (x!=x) return x;
    if (x>709.782712893384) return __builtin_inf();
    if (x< -745.1332191019411) return 0;
    unsigned h=real_high(x);
    if (h<=0x3e300000) return 1+x;
    int k=0;
    double a=x,l=0;
    if (h>0x3fd62e42) {
        k=h>=0x3ff0a2b2 ? (int)(1.4426950408889634*x+(x<0?-.5:.5)) : (x<0?-1:1);
        a=x-k*.6931471803691238;
        l=k*1.9082149292705877e-10;
        x=a-l;
    }
    double c=real_exp_poly(x);
    return real_scale(1+(x*c/(2-c)-l+a),k);
}
[[maybe_unused]] static double real_log(double x) {
    TRIG_FP
    if (!x) return -__builtin_inf();
    if (x<0) return __builtin_nan("");
    if (!(x<=DBL_MAX)) return x;
    bool sub=x<0x1p-1022;
    if (sub) x*=0x1p54;
    unsigned u=real_high(x)+0x95f62;
    int n=(int)(u>>20)-1023-(sub?54:0);
    double f=real_set_high(x,(u&0xfffff)+0x3fe6a09e)-1;
    double q=.5*f*f,s=f/(2+f),z=s*s,w=z*z;
    double a=w*(.3999999999940942+w*(.22222198432149784+w*.15313837699209373));
    double b=z*(.6666666666666735+w*(.2857142874366239+w*(.1818357216161805+w*.14798198605116586)));
    return s*(q+(b+a))+n*1.9082149292705877e-10-q+f+n*.6931471803691238;
}

[[maybe_unused]] static double real_pow(double x,double y) {
    TRIG_FP
    if (!y || x==1) return 1;
    if (x!=x || y!=y) return __builtin_nan("");
    double a=__builtin_fabs(x),ay=__builtin_fabs(y);
    if (ay>DBL_MAX) return a==1?1:((a>1)==(y>0)?__builtin_inf():0.);
    if (y==1) return x;
    if (y==-1) return 1/x;
    if (y==2) return x*x;
    if (y==.5 && x>0) return real_sqrt(x);
    bool integral=ay>=0x1p53 || (double)(uint64_t)ay==ay;
    double sign=__builtin_signbit(x) && integral && ay<0x1p53 && ((uint64_t)ay&1)?-1:1;
    if (!a || a>DBL_MAX) return sign*(y<0?1/a:a);
    if (x<0 && !integral) return __builtin_nan("");
    if (a==1) return sign;
    unsigned h=real_high(a),iy=real_high(y);
    double hi,lo;
    if (iy>0x41e00000) {
        if (iy>0x43f00000 || h<0x3fefffff || h>0x3ff00000)
            return (a>1)==(y>0) ? sign*__builtin_inf() : sign*0.;
        double t=a-1,w=t*t*(.5-t*(1./3-t*.25));
        double u=1.4426950216293335*t,v=t*1.9259629911266175e-8-w*1.4426950408889634;
        hi=real_cut(u+v);
        lo=v-(hi-u);
    } else {
        bool sub=h<0x100000;
        if (sub) { a*=0x1p53; h=real_high(a); }
        unsigned j=h&0xfffff;
        bool k=j>0x3988e && j<0xbb67a;
        unsigned ix=j+(j>=0xbb67a?0x3fe00000:0x3ff00000);
        int n=(int)(h>>20)-(int)(ix>>20)-(sub?53:0);
        double b=k?1.5:1,dp=k?.5849624872207642:0;
        a=real_set_high(a,ix);
        double u=a-b,v=1/(a+b),s=u*v,sh=real_cut(s);
        double th=real_set_high(0,((ix>>1)|0x20000000)+(k?0xc0000:0x80000));
        double sl=v*((u-sh*th)-sh*(a-(th-b))),z=s*s;
        double r=z*z*(.5999999999999946+z*(.4285714285785502+z*(.33333332981837743+
            z*(.272728123808534+z*(.23066074577556175+z*.20697501780033842)))))+sl*(sh+s);
        double t=real_cut(3+sh*sh+r),p=sh*t,q=sl*t+(r-((t-3)-sh*sh))*s;
        double ph=real_cut(p+q),pl=q-(ph-p),zh=.9617967009544373*ph;
        double zl=-7.028461650952758e-9*ph+pl*.9617966939259756+(k?1.350039202129749e-8:0);
        hi=real_cut(zh+zl+dp+n);
        lo=zl-(((hi-n)-dp)-zh);
    }
    double yh=real_cut(y),l=(y-yh)*hi+y*lo,p=yh*hi,z=l+p;
    if (z>1024 || (z==1024 && l+8.008566259537294e-17>z-p)) return sign*__builtin_inf();
    if (z< -1075 || (z== -1075 && l<=z-p)) return sign*0.;
    int n=real_high(z)>0x3fe00000 ? (int)(z+(z<0?-.5:.5)) : 0;
    double h1=p-n,t=real_cut(l+h1),u=t*.6931471824645996;
    double v=(l-(t-h1))*.6931471805599453-t*1.904654299957768e-9;
    double r=u+v,w=v-(r-u),c=real_exp_poly(r);
    return sign*real_scale(1-(r*c/(c-2)-(w+r*w)-r),n);
}
