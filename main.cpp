#include "Integer\BigNum.h"
#include <iostream>
#include "hexkit.h"
#include "Integer\stdintex.h"
#include "Integer\gmp.h"
using namespace std;

int test_base64();

int test_3des();

int test_bignum();

int test_rsa();

int test_gmp_vs_bignum();

int test_gg_qumul_vs_umul();


int main() {
    // test_base64();
    // test_3des();
    // test_bignum();
    // test_rsa();
    return test_gmp_vs_bignum();
    // return test_gg_qumul_vs_umul();
}
