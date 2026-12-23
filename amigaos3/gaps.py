#!/usr/bin/env python3
"""Minimal cases of the C constructs FFmpeg relies on.  Compiles and assembles
each with AC and lists those that fail.  Usage: gaps.py [NAME...]"""
import os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
A = os.environ.get("AC_HOME") or os.path.normpath(HERE + "/../../TCC/src/ac")
T = {
'self_macro': '#define f f\nstatic int f(int a){return a;} int g(void){return f(1);}',
'self_macro_fn': '#define f(x) f(x,1)\nint (f)(int,int); int g(void){return f(1);}',
'pragma_operator': '#define P _Pragma("GCC diagnostic push")\nP\nint x;',
'nested_designator': 'struct A{int a,b;}; struct B{struct A p; int c;}; struct B x={.p.a=1,.p.b=2,.c=3};',
'nested_designator_index': 'struct A{int a[3];}; struct A x={.a[1]=1};',
'designator_order': 'struct A{int a,b;}; struct A x={.b=1,.a=2};',
'designator_order_local': 'struct A{int a,b;}; int g(struct A*); int f(int q){struct A x={.b=q,.a=2}; return g(&x);}',
'designator_order_index': 'int x[4]={[2]=1,[0]=2};',
'literal_file_array': 'const int *p=(const int[]){1,2};',
'literal_file_address': 'struct A{int a;}; const struct A *p=&(const struct A){1};',
'literal_file_value': 'struct A{int a;}; struct A p=(struct A){1};',
'literal_file_member': 'struct A{const int*p;int n;}; const struct A x={.p=(const int[]){1,2},.n=2};',
'literal_static_local': 'int f(void){static const int *const p=(const int[]){1,2}; return *p;}',
'literal_local_array': 'int g(const int*); int f(int a){return g((const int[]){a,2,3});}',
'literal_local_byte_array': 'int g(unsigned char*); int f(void){return g((unsigned char[]){129});}',
'literal_nested': 'struct U{int k; union{unsigned long long m; void*p;}u;int*o;}; int g(struct U*); int f(void){return g(&(struct U){.k=1,.u={.m=3},.o=0});}',
'literal_positional_union': 'struct U{int k; int n; union{unsigned long long m; void*p;}u;}; void f(struct U*x){*x=(struct U){1,2,{3}};}',
'literal_assign': 'struct U{int k; union{unsigned long long m; void*p;}u;int*o;}; void f(struct U*x){*x=(struct U){.k=1,.u={.m=(1ULL<<2)|4},.o=(void*)0};}',
'literal_assign_zero': 'struct U{int k;int j;}; void f(struct U*x){*x=(struct U){0};}',
'literal_char_array': 'int g(const char*); int f(void){return g((char[32]){0});}',
'literal_string': 'int g(const unsigned char*); int f(void){return g((const unsigned char[]){"ab"});}',
'const_static_order': 'int f(void){const static int b=3; return b;}',
'tentative_unsized': 'static const int t[2]; static const int t[]={1,2}; int f(void){return t[1];}',
'array_static_param': 'int f(int a[static 4]){return a[0];}',
'array_const_param': 'int f(int a[const 4]){return a[0];}',
'array_restrict_param': 'int f(int b[restrict]){return b[1];}',
'abstract_ptr_to_array': 'typedef void F(int, int (*)[], char *); int f(int (*)[]);',
'fn_returning_fnptr': 'int h(int); static int (*sel(int a,int b))(int){return h;} int f(void){return sel(1,2)(3);}',
'vla': 'int g(int*); int f(int n){int a[n]; return g(a);}',
'vla_param': 'int f(int n,int a[n]){return a[0];}',
'vla_pointer': 'int f(int n,int (*a)[n]){return a[1][0];}',
'hex_float': 'double d=0x1.8p3;',
'include_next': '#include_next <stdio.h>',
'float_in_const_expr': 'char c[2*(1.0==1.0)-1];',
'float_cast_const_expr': 'int t[(int)(3.5*2)]; enum{A=(int)(1.5*4)};',
'designator_range': 'int t[8]={[1 ... 3]=2};',
'case_range': 'int f(int x){switch(x){case 1 ... 3:return 1;}return 0;}',
'statement_expr': 'int f(int x){return ({int y=x;y+1;});}',
'big_init': 'const unsigned short t[20000]={' + ','.join('%d' % (i % 999) for i in range(20000)) + '};',
'big_init_2d': 'const short t[300][64]={' + ','.join('{' + ','.join('%d' % (i + j) for j in range(64)) + '}' for i in range(300)) + '};',
'anon_union': 'struct A{int a; union{int b; float c;}; struct{int d;};}; int f(struct A*x){return x->b+x->d;}',
'bitfield': 'struct A{unsigned a:3; unsigned:5; int b:24;}; int f(struct A*x){return x->b;}',
'empty_macro_arg': '#define C(a,b) a##b\nint C(x,);',
'variadic_macro': '#define L(c,...) l(c,__VA_ARGS__)\nint l(int,...); int f(void){return L(1,"a",2);}',
'for_scope': 'int f(int n){int s=0; for(int i=0;i<n;i++)s+=i; for(int i=0;i<n;i++)s-=i;return s;}',
'attr_const': 'static __attribute__((const)) int z(int a){return a;} int f(void){return z(1);}',
'attr_after_static': 'static __attribute__((always_inline)) inline const char *z(int a){return a?"x":"y";} const char*f(void){return z(1);}',
'attr_aligned': 'struct A{int a __attribute__((aligned(16))); short b[4];}; static const unsigned char __attribute__((aligned(16))) t[4]={1};int f(void){return t[0];}',
'attr_packed': 'struct A{char a; int b;} __attribute__((packed)); char c[sizeof(struct A)==5?1:-1];',
'fnptr_tables': 'typedef void (*op)(char*,int); struct D{op tab[4][16]; op (*sel)(int);}; void f(struct D*d,int i,char*c){d->tab[1][i](c,i); d->sel(2)(c,1);}',
'fn_typedef': 'typedef int cb(int); struct S{cb *f;}; cb zz; int f(struct S*s){return s->f(1)+zz(1);}',
'enum_values': 'enum E{A=0x80000000u,B=-1,C=1<<4,D,}; int x[D];',
'switch_ll': 'int g(unsigned long long v){switch(v){case 1ULL<<40:return 1;}return 0;}',
'll_table': 'static const unsigned long long t[2]={0x8000000000000000ULL,1ULL<<33|1}; long long f(void){return t[1];}',
'address_const': 'static int b[10][4]; int *p=&b[2][1]; int *q=b[3]; int *r=b[1]+2;',
'string_address': 'const char*s=&"abc"[1];',
'offsetof_nested': '#include <stddef.h>\nstruct A{int a; struct{int c[4];}b;}; int x=offsetof(struct A,b.c[2]); char y[offsetof(struct A,b)];',
'option_union': 'struct O{const char*n; union{long long i; double d; const char*s;}u; double min,max;}; const struct O o[]={{"a",{.i=5},0,1},{"b",{.d=1.5},-3.4e38,1e9},{"c",{.s="x"}},{0}};',
'conditional_types': 'float f(int a,float b){return a?1:b;} void*g(int a,void*p,char*q){return a?p:q;} const char*h(int a){return a?"x":0;}',
'pointer_to_array': 'typedef short blk[64]; void g(short(*b)[64]); void f(void){blk x[6]; g(x);} int h(const int (*t)[3],int i){return t[i][1];}',
'nested_ptr_tables': 'static const short a[2]={1,2}; static const short*const t[2][2]={{a,a+1},{&a[1]}}; const short*f(int i){return t[i][0];}',
'local_aggregate': 'int g(int*); int f(int a){int x[3]={a,a+1}; int y[2][2]={{a}}; struct{int q;int r[2];}z={a,{1,a}}; return g(x)+g(y[1])+z.r[1];}',
'local_struct_copy': 'struct A{int a,b;}; struct A h(void); int f(struct A*p){struct A x=*p; struct A y=h(); struct A z[2]={*p,x}; return x.a+y.b+z[1].a;}',
'struct_member_from_call': 'struct R{int n,d;}; struct R h(int); int g(struct R); struct S{struct R r;}; int f(struct S*s){s->r=h(1); return g(s->r)+h(2).d+g(h(3));}',
'macro_recursion': '#define FN(n) int n(int x)\n#define DEF(a,b) FN(a##b){return x;}\nDEF(q,_r)\nDEF(q,_s)',
'nested_braces': 'struct R{int n,d;}; struct T{struct R r; const char*n; struct R q[2];}; const struct T t[]={[0]={.n="z"},[1]={.r={1,2},.n="x",.q={[1]={3,4}}}};',
'empty_init': 'struct A{int a;}; struct A x={}; void g(struct A*); void f(void){struct A y={}; g(&y);}',
'zero_length_array': 'struct A{int a; int b[0];}; int f(struct A*x){return sizeof(*x)+x->b[1];}',
'flexible_init': 'static const struct {int n; short d[];} t={2,{1,2}}; int f(void){return t.d[1];}',
'float_tables': 'const float t[]={1.0/3,-2*3.14159/4,(float)(1<<20),1e-5f*2,1/(1.5f+2)}; const int u[]={(int)(0.7071*65536+0.5),(int)(1.5f*2)};',
'float_to_int_init': 'const unsigned char t[]={(unsigned char)(1.5*3),300&255}; const long long v=(long long)(1.5*(1LL<<40));',
'll_float': 'double f(unsigned long long a){return a*0.5;} float g(long long a){return a;} long long h(float a){return a;}',
'unnamed_param': 'int f(int a,int){return a;}',
# second layer: seen once the cases above are out of the way
'inline_static': 'inline static int z(int a){return a;} int f(void){return z(1);}',
'inline_after_type': 'static int inline z(int a){return a;} int f(void){return z(1);}',
'iso646_identifiers': 'int f(int x){int and=x, or=2, xor=3; return and+or+xor;}',
'enum_in_struct': 'struct S{enum {ONE,TWO} state;}; int f(struct S*s){return s->state==TWO;}',
'enum_in_struct_typedef': 'typedef struct S{int a; enum {ONE,TWO} state;} S; int f(S*s){return s->state==TWO;}',
'func_name': 'const char *f(void){return __func__;}',
'function_name_gnu': 'const char *f(void){return __FUNCTION__;}',
'switch_do_body': 'int g(int); void f(int n){switch(n&3) do {case 0: g(1); case 1: g(2);} while(n-->0);}',
'switch_ll_far_apart': 'int f(unsigned long long v){switch(v){case 0x415550522D484452ULL:return 1; case 0x4255494C44564552ULL:return 2; case 3:return 3;}return 0;}',
'switch_ll_const_expr': 'int f(unsigned long long v){switch(v){case (0x7A561F5F04ADULL+(((unsigned long long)(78<<8)+77)<<48)):return 1;}return 0;}',
'forward_enum': 'typedef enum E E; int f(E *e);',
'array_of_struct_from_expr': 'struct A{int a,b;}; int g(struct A*); int f(struct A*p){struct A z[]={*p,{0}}; return g(z);}',
'local_designators': 'struct T{int f,p;}; int g(struct T*); int f(int a){struct T t={.f=a,.p=2}; return g(&t);}',
'local_array_designators': 'int f(int a,int i){int t[3]={[0]=a,[2]=a+1}; return t[i];}',
'double_to_int_overflow': 'const int t[]={(int)(0.3611589903f*2147483648.0+0.5),-(int)((0.3611589903f)*2147483648.0+0.5)};',
'fnptr_param_array': 'int f(int (*(*p)[2])(int)){return (*p)[1](3);}',
'postinc_neg_index': 'int f(const unsigned char*p,int c){for(c=p++[-1];c<*p;c++);return c;}',
'case_brace_default': 'int g(int); int f(int a){switch(a){case 1:{g(1);} break; case 2: if(a)g(2); default: g(3);} return 0;}',
'enum_decl_in_for': 'enum E{A,B}; int g(int); void f(int n,const enum E*t){for(int i=0;i<n;i++){enum E e=t[i]; g(e);}}',
'big_frame': 'int g(int*,int*); int f(void){int a[10000]; int b[10]; return g(a,b);}',
'struct_ll_pair': 'long long f(long long*a,long long*b,int n){long long s=0; while(n--)s+=*a++**b++; return s;}',
'label_before_default': 'int g(int); void f(int a){switch(a){case 1: goto x; x: default: g(a);}}',
'call_through_conditional': 'int a(int),b(int); int f(int x){return (x?a:b)(x);}',
'pointer_add_assign_ll': 'void f(char **p,unsigned long long v){*p+=v;}',
'dead_code_after_return': 'int g(int); void q(const char*); typedef signed char sb[2][30][64]; void f(sb a,sb b,int nb,int c,int s){int h,i,j,t,u,v,w,x,y,e,m; long long l; if(!s){q("x"); return; for(h=0;h<nb;h++)for(i=0;i<30;i++)for(j=1;j<63;j++){u=a[h][i][j]-10;if(u<0)u=0;v=w=x=0;if(i>1){v=a[h][i-2][j]+3;if(v<0)v=0;}if(i>0){w=a[h][i-1][j]+3;if(w<0)w=0;}if(i<29){x=a[h][i+1][j]-6;if(x<0)x=0;}t=a[h][i][j+1]*2-x-w-v-u;if(t<0)t=0;b[h][i][j+1]=t&0xff;} y=0;for(h=0;h<nb;h++)for(i=0;i<30;i++)for(j=0;j<64;j++)y+=b[h][i][j]; l=0x66666667LL*(y*10);e=(l>>32)/8+((l&0xffffffff)>>31);for(h=0;h<nb;h++)for(i=0;i<30;i++)for(j=0;j<64;j++){m=b[h][i][j]*e*10;if(m<0)m+=0xff;m/=256;a[h][i][j]=m;}}else{for(h=0;h<nb;h++)for(i=0;i<30;i++)for(j=0;j<64;j++)a[h][i][j]=c;}}',
'typeof': 'int f(int*a){typeof(*a) t=a[0]; return t;}',
}
def main():
    os.chdir(tempfile.mkdtemp())
    names = sys.argv[1:] or list(T); bad = 0
    for n in names:
        with open(n + ".c", "w") as f: f.write(T[n] + "\n")
        try:
            p = subprocess.run([A + "/AC", "-q", "-c", "-code=far", "-cpu=68020",
                "-I" + A + "/src/include", "-o", n + ".s", n + ".c"],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=5)
            o = p.stdout.decode("latin-1"); m = re.search(r"error: .*", o)
            why = m[0] if m else "exit %d" % p.returncode if p.returncode else None
        except subprocess.TimeoutExpired: why = "compiler hang"
        if not why:
            p = subprocess.run([A + "/build/host-tools/A68k", "-q0", "-o" + n + ".o", n + ".s"],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if p.returncode: why = "A68k: " + p.stdout.decode("latin-1").strip()[:150]
        if why: bad += 1; print("%-26s %s" % (n, why[:120]))
    print("%d of %d cases build" % (len(names) - bad, len(names)))
main()
