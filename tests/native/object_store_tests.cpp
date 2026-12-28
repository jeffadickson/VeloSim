// The store of compiled objects and generated models, and the digest that its keys use.
#include "generator_cache.hpp"
#include "object_store.hpp"
#include "sha256.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using velosim::compiler::GeneratorCache;
using velosim::compiler::ObjectStore;
using velosim::compiler::Sha256;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("FAILED: %s\n", what);
    ++failures;
}
static void write(const fs::path& path, const std::string& text) { std::ofstream(path, std::ios::binary) << text; }
static std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}
static std::string digest(const std::string& text) {
    Sha256 hash;
    hash.bytes(text);
    return hash.hex();
}
static std::vector<fs::path> entries(const fs::path& folder) {
    std::vector<fs::path> out;
    for (const auto& e : fs::recursive_directory_iterator(folder))
        if (e.path().extension() == ".obj") out.push_back(e.path());
    return out;
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    // The examples of FIPS 180-4, and a million times "a"
    check(digest("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "digest of nothing");
    check(digest("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "digest of abc");
    check(digest("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "digest of 56 bytes");
    check(digest(std::string(1'000'000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "digest of a million bytes");
    Sha256 first, second;
    first.add("ab"), first.add("c"), second.add("a"), second.add("bc");
    check(first.hex() != second.hex(), "borders between texts count");

    check(ObjectStore::parse_size("500M") == uintmax_t{500} << 20 && ObjectStore::parse_size("5g") == uintmax_t{5} << 30 &&
              ObjectStore::parse_size("7") == uintmax_t{7} << 20 && ObjectStore::parse_size("0") == 0, "sizes");
    for (const char* wrong : {"", "G", "5T", "-1", "1.5G", "5 G", "99999999999999999999"}) {
        bool thrown = false;
        try { ObjectStore::parse_size(wrong); } catch (const std::invalid_argument&) { thrown = true; }
        check(thrown, wrong);
    }

    const fs::path root = fs::path(argv[1]) / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const fs::path folder = root / "store", object = root / "a.o", out = root / "out.o";
    fs::create_directories(root);
    const std::string key = digest("one"), other = digest("two"), content("ELF\0\n\r\n\xff code", 14);
    write(object, content);
    const ObjectStore store(folder, 1 << 20);
    check(!store.fetch(key, out) && !fs::exists(out), "an empty store");
    store.store(key, object);
    check(store.fetch(key, out) && read(out) == content, "the same bytes come back");
    check(!store.fetch(other, out), "another key");

    const fs::path entry = entries(folder).at(0);
    const std::string whole = read(entry);
    std::string changed = whole;
    changed.back() ^= 1;
    for (const std::string& damaged : {std::string(), whole.substr(0, 20), whole.substr(0, whole.size() - 1), whole + "x", changed, whole.substr(1)}) {
        write(entry, damaged);
        check(!store.fetch(key, out), "a damaged entry");
        check(!fs::exists(entry), "a damaged entry is removed");
    }
    store.store(key, object);
    const fs::path wrong = folder / other.substr(0, 2) / (other.substr(2) + ".obj");
    fs::create_directories(wrong.parent_path());
    fs::copy_file(entry, wrong);
    check(!store.fetch(other, out), "an entry under a wrong name");

    const ObjectStore none(root / "none", 0);
    none.store(key, object);
    check(!none && !none.fetch(key, out) && !fs::exists(root / "none"), "a store that is off");
    write(root / "file", "");
    const ObjectStore broken(root / "file", 1 << 20);
    broken.store(key, object);
    broken.trim(1 << 20);
    check(!broken.fetch(key, out), "a folder that can't be used is only a miss");

    // Several builds that store and read the same keys
    std::vector<std::thread> threads;
    std::atomic<int> wrong_reads{0};
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&, t] {
            const fs::path mine = root / ("t" + std::to_string(t));
            for (int i = 0; i < 100; ++i) {
                const std::string text(20'000, static_cast<char>('a' + i % 5)), k = digest(text);
                write(mine, text);
                store.store(k, mine);
                if (store.fetch(k, mine) && read(mine) != text) ++wrong_reads;
            }
        });
    for (auto& t : threads) t.join();
    check(wrong_reads == 0, "side by side");

    // Ten entries of 10 KB in a store of 50 KB: the ones used last stay.
    const fs::path small = root / "small";
    const ObjectStore limited(small, 50 << 10);
    std::vector<std::string> keys;
    for (int i = 0; i < 10; ++i) {
        write(object, std::string(10 << 10, static_cast<char>('a' + i)));
        keys.push_back(digest(std::to_string(i)));
        limited.store(keys.back(), object);
        fs::last_write_time(small / keys.back().substr(0, 2) / (keys.back().substr(2) + ".obj"), fs::file_time_type::clock::now() - std::chrono::hours(20 - i));
    }
    check(limited.fetch(keys[0], out), "the oldest, used now");
    limited.trim(1 << 20);
    check(limited.fetch(keys[0], out) && limited.fetch(keys[9], out) && !limited.fetch(keys[1], out), "trimming removes what was unused longest");
    check(entries(small).size() == 4, "trimming goes below the limit");
    for (int i = 0; i < 10; ++i) limited.store(keys[static_cast<size_t>(i)], object);
    limited.trim(1);
    check(entries(small).size() == 10, "no second look within ten minutes");
    limited.trim(1 << 20);
    check(entries(small).size() == 4, "but at once after storing much");

    // Generated models
    const ObjectStore models(root / "models", uintmax_t{1} << 30);
    const std::string design = (root / "design.uhdm").string(), groups = (root / "groups").string(), rules = (root / "rules").string();
    const std::string large(GeneratorCache::kSmallestDesign, 'd');
    write(design, large);
    write(groups, "1 2 3");
    const auto cache = [&](std::vector<std::string> options, const ObjectStore& from) {
        options.insert(options.begin(), {design, "out.h"});
        return GeneratorCache(options, from);
    };
    using vsim_log::Level;
    const GeneratorCache::Generated made{{{Level::info, "one\n"}, {Level::warning, "12\n\n34\n"}}, "5\n6\nmodel\n"};
    const std::vector<std::string> usual{"--trace", "--timescale", "1ns/1ps", "--groups", groups};
    check(!cache(usual, models).find(), "no model yet");
    cache(usual, models).keep(made);
    const auto again = cache(usual, models).find();
    check(again && again->messages == made.messages && again->model == made.model, "the same model and messages come back");
    check(GeneratorCache({design, "elsewhere.h", "--trace", "--timescale", "1ns/1ps", "--groups", groups}, models).find().has_value(), "another output file");
    for (const std::vector<std::string>& options : std::vector<std::vector<std::string>>{
             {}, {"--trace"}, {"--trace", "--timescale", "1ns/1ns", "--groups", groups}, {"--timescale", "1ns/1ps", "--trace", "--groups", groups},
             {"--four-state", "--timescale", "1ns/1ps", "--groups", groups}})
        check(!cache(options, models).find() && !cache(options, models).key().empty(), "other options");
    for (const std::vector<std::string>& options : std::vector<std::vector<std::string>>{
             {"--coverage-line"}, {"--stats", "s"}, {"--systemc", "a", "b"}, {"--split-initial", "a.cpp", "."}, {"--new-option"}, {"--timescale"},
             {"--groups", rules}, {"extra"}})
        check(cache(options, models).key().empty(), "options that no key covers");
    write(groups, "1 2 4");
    check(!cache(usual, models).find(), "another content of a file that an option names");
    write(groups, "1 2 3");
    check(cache(usual, models).find().has_value(), "the first content again");
    write(groups, "");
    check(cache(usual, models).key().empty(), "an empty file");
    write(groups, "1 2 3");
    std::string other_design = large;
    other_design[large.size() / 2] = 'e';
    write(design, other_design);
    check(!cache(usual, models).find(), "another design");
    const GeneratorCache early = cache(usual, models);
    write(design, large + "x");
    early.keep(made);
    write(design, other_design);
    check(!cache(usual, models).find(), "a design that changed meanwhile isn't kept");
    write(design, large.substr(1));
    check(cache(usual, models).key().empty(), "a small design");
    write(design, large);
    check(cache(usual, none).key().empty() && !cache(usual, none).find(), "a cache that is off");
    models.put(cache(usual, models).key(), "2\n2\n4\none\n3\n99\nx");
    check(!cache(usual, models).find(), "messages that end too early");

    fs::remove_all(root);
    if (!failures) std::puts("ok");
    return failures != 0;
}
