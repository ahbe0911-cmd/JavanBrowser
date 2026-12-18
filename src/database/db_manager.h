#pragma once

#include <filesystem>
#include <cstdint>
#include <optional>
#include <mutex>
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

struct Tariff {
    int id;
    std::string title;
    std::int64_t price;
    std::string category;
};
struct DailyReport {
    std::int64_t count;
    std::int64_t total;
};

class DbManager {
public:
    static DbManager& Instance();

    bool Initialize(const std::filesystem::path& db_path);
    void Close();
    std::string Setting(const std::string& key);
    bool SetSetting(const std::string& key, const std::string& value);

    bool SaveCustomerProfile(const CustomerProfile& profile);
    std::vector<CustomerProfile> ListCustomerProfiles();
    std::optional<CustomerProfile> GetCustomerProfile(int id);
    bool DeleteCustomerProfile(int id);
    bool BackupDatabase(const std::filesystem::path& dest_path);
    bool SaveTariff(const Tariff& tariff);
    std::vector<Tariff> ListTariffs();
    bool RecordTransaction(const std::string& customer, int tariff_id);
    std::optional<DailyReport> GetDailyReport();

private:
    DbManager() = default;
    ~DbManager();

    bool ExecuteSchema();
    std::vector<CustomerProfile> ReadProfiles(std::optional<int> id);

    std::mutex db_mutex_;
    sqlite3* db_ = nullptr;
};

}  // namespace javan::db
