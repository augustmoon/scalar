#include "bigint.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>

namespace {
using Limb=BigInt::Limb;
std::vector<Limb> schoolbook(const std::vector<Limb>& a,const std::vector<Limb>& b) {
    std::vector<Limb> r(a.size()+b.size());
    for(std::size_t i=0;i<a.size();++i) {
        std::uint64_t carry=0;
        for(std::size_t j=0;j<b.size();++j) {
            const std::uint64_t v=static_cast<std::uint64_t>(a[i])*b[j]+r[i+j]+carry;
            r[i+j]=static_cast<Limb>(v); carry=v>>32;
        }
        r[i+b.size()]=static_cast<Limb>(carry);
    }
    while(!r.empty()&&!r.back())r.pop_back();
    return r;
}
}

int main() {
    std::mt19937_64 rng(0x504152414C4C454CULL);
    for(std::size_t n:{128U,129U,200U,255U}) {
        std::vector<Limb> a(n),b(n+1);
        for(auto& x:a)x=static_cast<Limb>(rng());
        for(auto& x:b)x=static_cast<Limb>(rng());
        a.back()|=0x80000000U; b.back()|=0x80000000U;
        if(BigInt::from_limbs(a)*BigInt::from_limbs(b) !=
           BigInt::from_limbs(schoolbook(a,b))) {
            std::cerr<<"parallel Toom product mismatch at "<<n<<" limbs\n";
            return 1;
        }
    }
    std::cout<<"Parallel Toom differential tests passed.\n";
}
