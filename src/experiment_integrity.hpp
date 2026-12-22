#ifndef TA6404_EXPERIMENT_INTEGRITY_HPP
#define TA6404_EXPERIMENT_INTEGRITY_HPP

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ta6404::experiment::integrity {

// SHA-256 (FIPS 180-4), over exact binary bytes. No external runtime dependency.
inline std::string sha256(std::string_view bytes) {
    constexpr std::uint32_t k[] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };
    std::array<std::uint32_t,8> state{
        0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
    };
    const auto rotr=[](std::uint32_t x, unsigned n){return (x>>n)|(x<<(32-n));};
    std::vector<unsigned char> padded(bytes.begin(),bytes.end());
    const std::uint64_t bit_length=static_cast<std::uint64_t>(bytes.size())*8;
    padded.push_back(0x80);
    while (padded.size()%64!=56) padded.push_back(0);
    for (int shift=56;shift>=0;shift-=8)
        padded.push_back(static_cast<unsigned char>(bit_length>>shift));
    for (std::size_t pos=0;pos<padded.size();pos+=64) {
        std::uint32_t w[64]{};
        for (std::size_t i=0;i<16;++i)
            for (std::size_t j=0;j<4;++j) w[i]=(w[i]<<8)|padded[pos+i*4+j];
        for (std::size_t i=16;i<64;++i) {
            const auto x=w[i-15], y=w[i-2];
            w[i]=w[i-16]+(rotr(x,7)^rotr(x,18)^(x>>3))+w[i-7]+(rotr(y,17)^rotr(y,19)^(y>>10));
        }
        auto a=state[0],b=state[1],c=state[2],d=state[3],e=state[4],f=state[5],g=state[6],h=state[7];
        for (std::size_t i=0;i<64;++i) {
            const auto t1=h+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+k[i]+w[i];
            const auto t2=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
            h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
        }
        state[0]+=a;state[1]+=b;state[2]+=c;state[3]+=d;
        state[4]+=e;state[5]+=f;state[6]+=g;state[7]+=h;
    }
    constexpr char hex[]="0123456789abcdef";
    std::string result;
    result.reserve(64);
    for (auto word:state)
        for (int shift=28;shift>=0;shift-=4) result.push_back(hex[(word>>shift)&15]);
    return result;
}

struct InputDigest { std::string_view file, digest; };
// Fixed synthetic workload fingerprints. These match datasets/SHA256SUMS;
// compiling them into the loader also detects changes to the on-disk checksum list.
inline constexpr InputDigest expected[] = {
    {"dataset_manifest.csv", "e421af38aeedd1277ef6ebe81563156371879afe1d4e05c1e989a24ede8ee429"},
    {"raw_data/D0_100.tsv", "589e2db1676b207dbfe42856d3db638f617d5b181e3aefb3214d47604afd0238"},
    {"raw_data/D0_1000.tsv", "e93b7e2393eadb0feda3d419b830e345e26b4f8653313d00aea5ba9436591f40"},
    {"raw_data/D0_10000.tsv", "e17ec52b542c1af1a2e3b2669b36c3b845ac7c9080391081b4042b021c219f97"},
    {"raw_data/D0_10000_queries.tsv", "fd4bbfea54a5d8a6fe62758df93a065c702b39ced1da1ee9c784447a34bb6d6f"},
    {"raw_data/D0_1000_queries.tsv", "cd438f91dadab827f5a84448bd12d7ee1147a30334d6190e36f86c56dcf0b5c6"},
    {"raw_data/D0_100_queries.tsv", "0bae152f207a881623650f55511b9aae8776b2fd5baa23a4eb6222ed4471ed8a"},
    {"raw_data/D0_500.tsv", "f5032ee175801d144dc4b81408bc3228ebb0396728f5b78e7aaf9744c96962e2"},
    {"raw_data/D0_5000.tsv", "807ce856bf96f05f08b00af1399cab028a376be165f9e19e79435befd965df7c"},
    {"raw_data/D0_50000.tsv", "cf8b6496f3de912d6635cb39991a472c72762feed5bb1f03c501c02fc33b2c4f"},
    {"raw_data/D0_50000_queries.tsv", "47197169192259404681a4d69a159d3a8a931c2aa9843ba7ccb0d1d2e37190c9"},
    {"raw_data/D0_5000_queries.tsv", "26a8ca3f622c856dfefc69635a866e0c0ec2b0ce4bcef781de6b573fd0b51201"},
    {"raw_data/D0_500_queries.tsv", "ab0cc0498198770cc0bd7df5c196d9ceb9df4d32d65a37e90faaca19a0447007"},
    {"raw_data/D2_100.tsv", "fe61ce7ef74c5f94328e8505bdaacb07ac7bfc2ba6b59d6b5a3937f55fd7d13a"},
    {"raw_data/D2_1000.tsv", "2475f889520c2cee6c4b0450abd1a027613b3233809617b93712bbdb44893abf"},
    {"raw_data/D2_10000.tsv", "544a2a2607f2a1f0b1e1f49eba5b93499d3499490d2162617c05a98e8e700633"},
    {"raw_data/D2_10000_queries.tsv", "61bc043806ed5e1f6d46fd8e7ab4c08411a19b156e126dff18d2b3ba4fd52c6b"},
    {"raw_data/D2_1000_queries.tsv", "d2e49f2f0322d9c7248e23ca52371f0df6f103370537f5212dcd2aacc009ec98"},
    {"raw_data/D2_100_queries.tsv", "ddb81507471dbcfa087b7c6acf49657760d3c8158eacafd4ec228a2782b6efec"},
    {"raw_data/D2_500.tsv", "b8e8472404615db86b73133309b55a070cb729280ee4f4a0084f1068f26ba534"},
    {"raw_data/D2_5000.tsv", "a002a4eb1368cc0818172ba18f2b6e035adde3518ab62c97f6c0b66a0d068956"},
    {"raw_data/D2_50000.tsv", "d26a75871a57ea9df12ba9f6b211444f99e650e98772e0676c6d6a66dc2320a7"},
    {"raw_data/D2_50000_queries.tsv", "b7e0da3486eba6a9351b8031fa6c3f6dbab349233e870c6f4ed817ec3c11d1af"},
    {"raw_data/D2_5000_queries.tsv", "9af6d09d59371beb2fb4b9d939a05188b7c9ca82177e2e3dc6f17c56e7aa1647"},
    {"raw_data/D2_500_queries.tsv", "85e2fd665d1248ee17f35f9dc97e087f0aa3956d6003e85931fd72e7dd156cfe"},
    {"raw_data/D3_100.tsv", "85129686348bf4fef022bbc0544af4dc7ed57e439923094aa01b9ec34fae154b"},
    {"raw_data/D3_100_queries.tsv", "63b8ced94d8b8841c7aa94d11774193b32d804283aa02ae81437808f299b68a0"},
    {"raw_data/D3_500.tsv", "fcd92e2833f557f6c53a47e59c6d136c06dd6813c7975f011e39524859a034e5"},
    {"raw_data/D3_500_queries.tsv", "c48aafa188e36dc6694cdee49eeb970b5cbdd5f4482276691a826edd64d7c368"},
    {"raw_data/D4_100.tsv", "b377bb15075508233ecee2ecd5202c4dd6b70e8e749f78fcea8e7a6ca50f803e"},
    {"raw_data/D4_1000.tsv", "4fb9154d3dc1000efd3897d5f9c25f0af11850ded827221a396969c57d58dba1"},
    {"raw_data/D4_1000_queries.tsv", "fc4fe9db0efa94685abb4032dc7e8272fb2cf26e26c162a2069d8fa3c4f69ba8"},
    {"raw_data/D4_100_queries.tsv", "850b8611854ecbaedcdc81e62588073da29731b30d416175f90fde02745f3f16"},
    {"raw_data/D4_250.tsv", "03bcfa6d38df8ce5417ddde59951df679aa993dda3dda649f470968e722ee5e5"},
    {"raw_data/D4_250_queries.tsv", "c60038cde19f0f732a4f042ce2d42ec9ff92c4d14757736731b6242ca9e924ef"},
    {"raw_data/D4_500.tsv", "cde7b8d2c60cf376d9113588ef7ad1c14fb88c84da4f04c91b0be7c5608ccdd1"},
    {"raw_data/D4_500_queries.tsv", "6e989f291500c1bf2119fb95a00c3b2bcb1ed54012cb88ef22e596959b8cc394"},
    {"raw_data/M_128.tsv", "f5c21e37a2b9e59a8e9b08cc55b7952f7196dbc52da1004c860641940724c086"},
    {"raw_data/M_128_queries.tsv", "9e4a44b205b997068e3ba9ceac04cbd76a58f5d7785d928ceeeca305027cdc9b"},
    {"raw_data/M_16.tsv", "a6583f840f983af7c2c6e72ccb80ccf0312ee47927b66ecde7257b048827a2af"},
    {"raw_data/M_16_queries.tsv", "4dc8dff0d8287ca1bb186edc011135294952e340c4ed38b7e541c126aea4844c"},
    {"raw_data/M_256.tsv", "e251a057ef58b7c2863165677245c86def71b2eb4a842b1b3e21df2a16ba24cd"},
    {"raw_data/M_256_queries.tsv", "2da08448a3f1cbd3e1bfaed0061a5f747b45c74b9b5a74daf6df02056f9314a5"},
    {"raw_data/M_32.tsv", "38d4cb3b731b6394fb34476f39cdf78dfc0b3398bcb8ccef369e20c7b2ab4e19"},
    {"raw_data/M_32_queries.tsv", "7e1cd63c9de50bbfed23adfff6f43a1f11577a0c394ab3b415880adf0fec2d5a"},
    {"raw_data/M_64.tsv", "50e306cb725e98a2d774b4e8fbd87a56810ea74c120355c48d1a516f9ccca7a1"},
    {"raw_data/M_64_queries.tsv", "b3f3ec0f09c7fc61dfd9497630edee15d24b8338c70f2bb16c0533c1472843c8"},
    {"raw_data/M_8.tsv", "de6e8fb7912c15405d2eaf77e1417387a21ad54cb91a1bf4a5cd2a888c8e7356"},
    {"raw_data/M_8_queries.tsv", "e11c18cd9f83d1fe4474481cbeb238505010fc49dd7be60ad04c7bfca6970869"},
};
static_assert(std::size(expected)==49, "expected 49 synthetic input fingerprints");

inline std::string verified_input(const std::filesystem::path& results, std::string_view relative) {
    for (const auto& entry:expected) {
        if (entry.file!=relative) continue;
        const auto path=results/std::string(relative);
        std::ifstream in(path,std::ios::binary);
        if (!in) throw std::runtime_error("cannot open fixed input: "+path.string());
        std::string bytes((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        if (in.bad() || sha256(bytes)!=entry.digest)
            throw std::runtime_error("SHA-256 input mismatch: "+path.string());
        return bytes;
    }
    throw std::runtime_error("unrecognized fixed input: "+std::string(relative));
}

} // namespace ta6404::experiment::integrity
#endif
