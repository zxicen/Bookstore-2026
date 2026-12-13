#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <filesystem>
#include <cstdint>

// ======================= MemoryRiver =======================
template<class T, int info_len = 2>
class MemoryRiver {
private:
    std::fstream file;
    std::string fileName;
    int sizeofT = sizeof(T);

    void ensure_open() {
        if (file.is_open()) {
            return;
        }

        file.open(fileName, std::ios::in | std::ios::out | std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("MemoryRiver: unable to open file " + fileName);
        }
    }

public:
    MemoryRiver() = default;

    MemoryRiver(const std::string& fileName) : fileName(fileName) {}

    ~MemoryRiver() {
        if (file.is_open()) file.close();
    }

    void initialise(std::string FN = "") {
        if (FN != "") {
            fileName = FN;
        }
        if (file.is_open()) {
            file.close();
        }
        file.open(fileName, std::ios::out | std::ios::binary | std::ios::trunc);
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

// ======================= Hash =======================
std::uint64_t hashIndex(const std::string& index) {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char ch : index) {
        h ^= ch;
        h *= 1099511628211ULL;
    }
    return h;
}

// ======================= Entry =======================
struct Entry {
    std::uint64_t hash;
    int value;
};

int cmp(const Entry &a, const Entry &b) {
    if (a.hash != b.hash) {
        return (a.hash < b.hash) ? -1 : 1;
    }
    if (a.value != b.value) {
        return (a.value < b.value) ? -1 : 1;
    }
    return 0;
}

// ======================= Block =======================
constexpr int B = 341;
struct Block {
    std::uint64_t hashes[B];
    int values[B];
    int size;

    Entry get(int i) const {
        return {hashes[i], values[i]};
    }

    void set(int i, const Entry &entry) {
        hashes[i] = entry.hash;
        values[i] = entry.value;
    }
};
static_assert(sizeof(int) == 4);
static_assert(sizeof(Block) == 4096);

// ======================= Head =======================
struct Head {
    Entry min;
    int size;
    int pos;
};

// ======================= BlockList =======================
struct BlockList {
    MemoryRiver<Block, 1024> data;
    std::vector<Head> heads;
    std::vector<int> empty;
    std::string headName;
    
    BlockList(const std::string &dataName, const std::string &headName) : data(std::move(dataName)), headName(std::move(headName)) {
        const bool dataExists = std::filesystem::exists(dataName);
        const bool headExists = std::filesystem::exists(headName);
        
        if (dataExists != headExists) {
            throw std::runtime_error("Data and head file existence mismatch.");
        }
        
        if (!dataExists) {
            data.initialise(dataName);
            return;
        }
        
        std::ifstream in(headName, std::ios::binary);
        
        int headCount = 0;
        int emptyCount = 0;
        if (!in.read(reinterpret_cast<char *>(&headCount), sizeof(int)) ||
            !in.read(reinterpret_cast<char *>(&emptyCount), sizeof(int))) {
            throw std::runtime_error("Failed to read head or empty count.");
        }
        heads.resize(headCount);
        empty.resize(emptyCount);
        for (int i = 0; i < headCount; ++i) {
            if (!in.read(reinterpret_cast<char *>(&heads[i]), sizeof(Head))) {
                throw std::runtime_error("Failed to read head data.");
            }
        }
        for (int i = 0; i < emptyCount; ++i) {
            if (!in.read(reinterpret_cast<char *>(&empty[i]), sizeof(int))) {
                throw std::runtime_error("Failed to read empty data.");
            }
        }
        
        in.close();
    }
    
    void saveHeads() {
        std::ofstream out(headName, std::ios::binary | std::ios::trunc);
        
        const int headCount = static_cast<int>(heads.size());
        const int emptyCount = static_cast<int>(empty.size());
        out.write(reinterpret_cast<const char *>(&headCount), sizeof(int));
        out.write(reinterpret_cast<const char *>(&emptyCount), sizeof(int));
        for (const auto &head : heads) {
            out.write(reinterpret_cast<const char *>(&head), sizeof(Head));
        }
        for (const auto &e : empty) {
            out.write(reinterpret_cast<const char *>(&e), sizeof(int));
        }
        
        out.close();
    }
    
    int storeNew(Block &block) {
        if (!empty.empty()) {
            int pos = empty.back();
            data.update(block, pos);
            empty.pop_back();
            return pos;
        }
        
        return data.write(block);
    }
    
    void insert(const Entry &entry) {
        if (heads.empty()) {
            Block block{};
            block.set(0, entry);
            block.size = 1;
            int pos = storeNew(block);
            heads.push_back({entry, 1, pos});
        } else {
            int l = findBlockIndex(entry);
            
            Head &head = heads[l];

            Block block{};
            data.read(block, head.pos);
            int left = lowerBound(block, entry);

            if (block.size < B) {
                for (int i = block.size; i > left; --i) {
                    block.set(i, block.get(i - 1));
                }
                block.set(left, entry);
                ++block.size;
                data.update(block, head.pos);
                head.min = block.get(0);
                head.size = block.size;
                return;
            }

            Block newBlock{};
            if (left == 0 || left == block.size) {
                newBlock.set(0, entry);
                newBlock.size = 1;
                int pos = storeNew(newBlock);
                heads.insert(heads.begin() + (left == 0 ? l : l + 1), Head{entry, 1, pos});
                return;
            }

            Entry merged[B + 1];
            for (int i = 0; i < left; ++i) {
                merged[i] = block.get(i);
            }
            merged[left] = entry;
            for (int i = left; i < B; ++i) {
                merged[i + 1] = block.get(i);
            }

            block.size = (B + 1) / 2;
            newBlock.size = B + 1 - block.size;
            for (int i = 0; i < block.size; ++i) {
                block.set(i, merged[i]);
            }
            for (int i = 0; i < newBlock.size; ++i) {
                newBlock.set(i, merged[block.size + i]);
            }

            data.update(block, head.pos);
            head.min = block.get(0);
            head.size = block.size;
            int pos = storeNew(newBlock);
            heads.insert(heads.begin() + l + 1, Head{newBlock.get(0), newBlock.size, pos});
        }
    }
    
    void erase(const Entry &entry) {
        if (heads.empty() || cmp(entry, heads.front().min) < 0) {
            return;
        }

        int index = findBlockIndex(entry);
        Head &head = heads[index];
        Block block{};
        data.read(block, head.pos);
        int pos = lowerBound(block, entry);
        if (pos == block.size || cmp(block.get(pos), entry) != 0) {
            return;
        }

        if (block.size == 1) {
            empty.push_back(head.pos);
            heads.erase(heads.begin() + index);
            return;
        }

        for (int i = pos + 1; i < block.size; ++i) {
            block.set(i - 1, block.get(i));
        }
        --block.size;

        auto next = heads.begin() + index + 1;
        const bool merge = next != heads.end() && block.size + next->size <= B / 2;
        if (merge) {
            Block successor{};
            data.read(successor, next->pos);
            for (int i = 0; i < successor.size; ++i) {
                block.set(block.size + i, successor.get(i));
            }
            block.size += successor.size;
        }

        data.update(block, head.pos);
        head.min = block.get(0);
        head.size = block.size;
        if (merge) {
            empty.push_back(next->pos);
            heads.erase(next);
        }
    }

    void find(const std::uint64_t &hash) {
        bool found = false;
        
        int l = 0;
        int r = heads.size();
        while (l + 1 < r) {
            int m = (l + r) / 2;
            if (heads[m].min.hash < hash) {
                l = m;
            } else {
                r = m;
            }
        }
        
        while (l < heads.size()) {
            Head &head = heads[l];
            if (head.min.hash > hash) {
                break;
            }
            
            Block block{};
            data.read(block, head.pos);
            
            bool shouldBreak = false;
            for (int i = 0; i < block.size; ++i) {
                if (block.get(i).hash == hash) {
                    std::cout << block.get(i).value << " ";
                    found = true;
                } else if (block.get(i).hash > hash) {
                    shouldBreak = true;
                    break;
                }
            }
            if (shouldBreak) {
                break;
            }
            ++l;
        }
        if (!found) {
            std::cout << "null";
        }
        std::cout << "\n";
    }

private:
    int findBlockIndex(const Entry &entry) const {
        int l = 0;
        int r = static_cast<int>(heads.size());
        while (l + 1 < r) {
            int mid = (l + r) / 2;
            if (cmp(heads[mid].min, entry) <= 0) {
                l = mid;
            } else {
                r = mid;
            }
        }
        return l;
    }

    static int lowerBound(const Block &block, const Entry &entry) {
        int l = 0;
        int r = block.size;
        while (l < r) {
            int mid = (l + r) / 2;
            if (cmp(block.get(mid), entry) < 0) {
                l = mid + 1;
            } else {
                r = mid;
            }
        }
        return l;
    }
};

int main() {
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);std::cout.tie(nullptr);
    
    BlockList dataBase("kv_data.bin", "kv_heads.bin");
    
    int n;
    std::cin >> n;
    
    std::string op, index;
    int value;
    while (n--) {
        std::cin >> op;
        if (op == "insert") {
            std::cin >> index >> value;
            Entry entry{hashIndex(index), value};
            dataBase.insert(entry);
        } else if (op == "delete") {
            std::cin >> index >> value;
            dataBase.erase({hashIndex(index), value});
        } else {
            std::cin >> index;
            dataBase.find(hashIndex(index));
        }
    }
    
    dataBase.saveHeads();
    
    return 0;
}
