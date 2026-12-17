#pragma once
#include <openssl/sha.h>
using mbedtls_sha256_context=SHA256_CTX;
inline void mbedtls_sha256_init(mbedtls_sha256_context*){}inline void mbedtls_sha256_free(mbedtls_sha256_context*){}
inline int mbedtls_sha256_starts_ret(mbedtls_sha256_context* p,int){return SHA256_Init(p)==1?0:-1;}
inline int mbedtls_sha256_update_ret(mbedtls_sha256_context* p,const uint8_t* d,size_t n){return SHA256_Update(p,d,n)==1?0:-1;}
inline int mbedtls_sha256_finish_ret(mbedtls_sha256_context* p,uint8_t* d){return SHA256_Final(d,p)==1?0:-1;}
