#include <openssl/evp.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <string>
#include <vector>
#include <system_error>
#include <unistd.h>

using namespace std;

string sha1(const filesystem::path& p, error_code& err) {
    err.clear();
    ifstream in(p, ios::binary);
    if (!in) {
        err = make_error_code(errc::io_error);
        return {};
    }

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        err = make_error_code(errc::not_enough_memory);
        return {};
    }

    bool ok = (EVP_DigestInit_ex(ctx, EVP_sha1(), nullptr) == 1);
    constexpr size_t BUF = 64 * 1024;
    vector<char> buf(BUF);

    while (ok && in) {
        in.read(buf.data(), static_cast<streamsize>(buf.size()));
        streamsize n = in.gcount();
        if (n > 0 && EVP_DigestUpdate(ctx, buf.data(), static_cast<size_t>(n)) != 1)
            ok = false;
    }
    if (in.bad())
        ok = false;

    unsigned char bytes[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    if (ok)
        ok = (EVP_DigestFinal_ex(ctx, bytes, &length) == 1);

    EVP_MD_CTX_free(ctx);

    if (!ok) {
        err = make_error_code(errc::io_error);
        return {};
    }

    const char* hex = "0123456789abcdef";
    string out;
    for (unsigned int i = 0; i < length; ++i) {
        out.push_back(hex[bytes[i] >> 4]); // старшие 4 бита, первый символ
        out.push_back(hex[bytes[i] & 0xF]); // младшие 4 бита, второй символ
    }
    return out;
}

bool hardlink(const filesystem::path& src, const filesystem::path& dst, error_code& err) {
    err.clear();

    string tmp = dst.string() + ".tmp" + to_string(::getpid());
    ::unlink(tmp.c_str());

    if (::link(src.c_str(), tmp.c_str()) != 0) {
        err = error_code(errno, generic_category());
        return false;
    }

    if (::rename(tmp.c_str(), dst.c_str()) != 0) {
        err = error_code(errno, generic_category());
        ::unlink(tmp.c_str());
        return false;
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        cerr << "Напишите: " << argv[0] << " /путь\n";
        return 1;
    }

    filesystem::path root = argv[1];
    error_code err;
    if (!filesystem::is_directory(root, err)) {
        cerr << "Неверный путь: " << root << "\n";
        return 1;
    }

    struct File { 
        filesystem::path path;
        uintmax_t size = 0;
    };
    unordered_map<string, vector<File>> hash_table;

    size_t files = 0;
    size_t errors = 0;
    for (auto it = filesystem::recursive_directory_iterator(root, filesystem::directory_options::skip_permission_denied, err);
         it != filesystem::recursive_directory_iterator(); it.increment(err))
    {
        if (err) { 
            err.clear(); 
            continue; 
        }

        const filesystem::directory_entry& de = *it;
        error_code error;

        if (!de.is_regular_file(error) || error) 
            continue;
        if (de.is_symlink(error) && !error) 
            continue;

        filesystem::path p = de.path();

        uintmax_t sz = de.file_size(error);
        if (error) {
            ++errors;
            continue;
        }
        
        string h = sha1(p, error);
        if (error) {
            cerr << "Хэш не вычислен: " << p << " (" << error.message() << ")\n";
            ++errors;
            continue;
        }

        string key = to_string(sz) + ":" + h;
        hash_table[key].push_back({ p, sz });
        ++files;
    }

    size_t replace = 0;
    for (auto& [key, vec] : hash_table) {
        if (vec.size() < 2)
            continue;

        const filesystem::path& base = vec[0].path;

        for (size_t i = 1; i < vec.size(); ++i) {
            const filesystem::path& dup = vec[i].path;
            error_code e;

            if (hardlink(base, dup, e)) {
                cout << "Заменено ссылкой: " << dup << " - " << base << "\n";
                ++replace;
            } 
            else {
                cerr << "Ошибка создания ссылки: " << dup << " - " << base << " (" << e.message() << ")\n";
                ++errors;
            }
        }
    }

    cout << "Количество файлов: " << files << ", уникальных хэшей: " << hash_table.size() << ", замен: " << replace << ", ошибок: " << errors << "\n";
    return errors ? 1 : 0;
}