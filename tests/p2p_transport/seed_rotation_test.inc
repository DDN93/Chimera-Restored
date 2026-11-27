// SPDX-License-Identifier: GPL-3.0-only
// Five separately authenticated, non-proprietary CE fixtures through four slots.
int seed_rotation(const fs::path &root, const fs::path &fixture) {
    using namespace ChimeraP2P;
    const auto maps = fs::absolute(root / "maps");
    require(fs::create_directory(maps), "Use a fresh output directory for rotation");
    const auto original = read(fixture);
    require(original.size() >= 2048 && original.compare(0x20, 8, "Test_Map") == 0, "Expected synthetic test map");
    std::string document = "# halo map torrents v1\n# serial 100\n";
    std::vector<SeedFile> files;
    for (unsigned i = 0; i < 5; ++i) {
        auto stem = std::string("rotate0") + char('a' + i);
        const auto name = stem + ".map";
        auto bytes = original;
        bytes.replace(0x20, 8, stem);
        const auto path = maps / name;
        write(path, bytes);
        std::array<unsigned char, 20> digest{};
        std::string pieces;
        for (std::size_t offset = 0; offset < bytes.size(); offset += piece_length) {
            const auto length = std::min<std::size_t>(piece_length, bytes.size() - offset);
            sha1_bytes(bytes.data() + offset, static_cast<unsigned long>(length), digest.data());
            pieces.append(reinterpret_cast<const char *>(digest.data()), digest.size());
        }
        const auto info = "d6:lengthi" + std::to_string(bytes.size()) + "e4:name" +
            std::to_string(name.size()) + ":" + name + "12:piece lengthi262144e6:pieces" +
            std::to_string(pieces.size()) + ":" + pieces + "e";
        sha1_bytes(info.data(), static_cast<unsigned long>(info.size()), digest.data());
        document += name + "\t1234abcd\t" + std::to_string(bytes.size()) + "\t262144\t" +
            hex(digest.data(), digest.size()) + "\tblake2b:" + blake2b256_hex(bytes) +
            "\tshare:" + std::string(64, 'a' + i) + "\n";
        files.push_back({path, maps, name, 0x1234abcd, true});
    }
    std::array<unsigned char, 32> seed{};
    std::array<unsigned char, 64> secret{}, sig{};
    PublicKey pub{};
    crypto_ed25519_key_pair(secret.data(), pub.data(), seed.data());
    const auto message = std::string(CATALOG_CONTEXT) + document;
    crypto_ed25519_sign(sig.data(), secret.data(), reinterpret_cast<const unsigned char *>(message.data()), message.size());
    const auto catalog = authenticate_loopback_seed_catalog(document, hex(sig.data(), sig.size()), pub);
    SeedOptions options;
    options.loopback_only = options.user_opt_in = true;
    options.loopback_rotation = 1s;
    std::size_t peak = 0;
    std::set<std::string> active, seen;
    std::atomic_bool cancel{false};
    const auto until = std::chrono::steady_clock::now() + 15s;
    run_seeding(catalog, files, options, cancel, [&](const SeedProgress &p) {
        require(p.state != SeedState::rejected, p.message);
        if (p.active) {
            active.insert(p.id);
            seen.insert(p.id);
            peak = std::max(active.size(), peak);
        } else if (p.state == SeedState::stopped) {
            active.erase(p.id);
        }
        if (seen.size() == files.size() || std::chrono::steady_clock::now() >= until) cancel = true;
    });
    require(peak == 4 && active.empty() && seen.size() == 5 && !torrent_port(), "Rotation or shutdown failed");
    std::cout << "PASS FIVE_SIGNED_MAPS_FOUR_ACTIVE_SLOTS_DISCONNECTED_CLEANLY\n";
    return 0;
}
