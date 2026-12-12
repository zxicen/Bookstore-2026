#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using std::string;
using std::fstream;
using std::ifstream;
using std::ofstream;

// ======================= MemoryRiver =======================
template<class T, int info_len = 2>
class MemoryRiver {
private:
    fstream file;
    string file_name;
    int sizeofT = sizeof(T);

    void ensure_open() {
        if (file.is_open()) {
            return;
        }

        file.open(file_name, std::ios::in | std::ios::out | std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("MemoryRiver: unable to open file " + file_name);
        }
    }

public:
    MemoryRiver() = default;

    MemoryRiver(const string& file_name) : file_name(file_name) {}

    ~MemoryRiver() {
        if (file.is_open()) file.close();
    }

    void initialise(string FN = "") {
        if (FN != "") {
            file_name = FN;
        }
        if (file.is_open()) {
            file.close();
        }
        file.open(file_name, std::ios::out | std::ios::binary | std::ios::trunc);
        int tmp = 0;
        for (int i = 0; i < info_len; ++i) {
            file.write(reinterpret_cast<char *>(&tmp), sizeof(int));
        }
        file.close();
    }

    void get_info(int &tmp, int n) {
        if (n < 1 || n > info_len) {
            return;
        }
        ensure_open();
        file.seekg((n - 1) * sizeof(int), std::ios::beg);
        file.read(reinterpret_cast<char *>(&tmp), sizeof(int));
    }

    void write_info(int tmp, int n) {
        if (n < 1 || n > info_len) {
            return;
        }
        ensure_open();
        file.seekp((n - 1) * sizeof(int), std::ios::beg);
        file.write(reinterpret_cast<char *>(&tmp), sizeof(int));
    }

    int write(T &t) {
        ensure_open();
        file.seekp(0, std::ios::end);
        int index = static_cast<int>(file.tellp());
        file.write(reinterpret_cast<char *>(&t), sizeofT);
        return index;
    }

    void update(T &t, const int index) {
        ensure_open();
        file.seekp(index, std::ios::beg);
        file.write(reinterpret_cast<char *>(&t), sizeofT);
    }

    void read(T &t, const int index) {
        ensure_open();
        file.seekg(index, std::ios::beg);
        file.read(reinterpret_cast<char *>(&t), sizeofT);
    }

    void Delete(int index) {}
};

struct entry {
    unsigned long long hash;
    int value;
};

int main() {
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);std::cout.tie(nullptr);
    
    int n;
    std::cin >> n;
    
    std::string op, index;
    int value;
    while (n--) {
        std::cin >> op;
        if (op == "insert") {
            std::cin >> index >> value;
        } else if (op == "delete") {
            std::cin >> index >> value;
        } else {
            std::cin >> index;
        }
    }
    
    return 0;
}
