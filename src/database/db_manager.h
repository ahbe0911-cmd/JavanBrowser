#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct sqlite3;

namespace javan::db {

struct CustomerProfile {
    int id = 0;
    std::string first_name;
    std::string last_name;
    std::string national_code;
    std::string mobile;
    std::string birth_date;
    std::string address;
    std::string postal_code;
};

class DbManager {
public:
    static DbManager& Instance();

    bool Initialize(const std::filesystem::path& db_path);
    void Close();

    bool SaveCustomerProfile(const CustomerProfile& profile);
    std::vector<CustomerProfile> ListCustomerProfiles();
    std::optional<CustomerProfile> GetCustomerProfile(int id);
    bool DeleteCustomerProfile(int id);

private:
    DbManager() = default;
    ~DbManager();

    bool ExecuteSchema();

    sqlite3* db_ = nullptr;
};

}  // namespace javan::db
