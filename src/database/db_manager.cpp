#include "database/db_manager.h"
#include "security/dpapi_crypto.h"
#include "sqlite3.h"

namespace javan::db {

using javan::security::DpapiCrypto;

DbManager& DbManager::Instance() {
    static DbManager instance;
    return instance;
}

DbManager::~DbManager() {
    Close();
}

bool DbManager::Initialize(const std::filesystem::path& db_path) {
    std::lock_guard lock(db_mutex_);
    if (db_) {
        return true;
    }

    std::filesystem::create_directories(db_path.parent_path());
    const auto u8_path = db_path.u8string();
    std::string utf8_path(reinterpret_cast<const char*>(u8_path.data()), u8_path.size());

    if (sqlite3_open(utf8_path.c_str(), &db_) != SQLITE_OK) {
        sqlite3_close(db_);
        db_ = nullptr;
        return false;
    }

    sqlite3_exec(db_, "PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON;", nullptr, nullptr, nullptr);
    return ExecuteSchema();
}

void DbManager::Close() {
    std::lock_guard lock(db_mutex_);
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

std::string DbManager::Setting(const std::string& key) {
    std::lock_guard lock(db_mutex_);
    sqlite3_stmt* stmt = nullptr;
    if (!db_ || sqlite3_prepare_v2(db_, "SELECT value FROM settings WHERE key=?",
                                   -1, &stmt, nullptr) != SQLITE_OK) return {};
    sqlite3_bind_text(stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    std::string result;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const auto* value = sqlite3_column_text(stmt, 0);
        if (value) result = reinterpret_cast<const char*>(value);
    }
    sqlite3_finalize(stmt);
    return result;
}

bool DbManager::SetSetting(const std::string& key, const std::string& value) {
    std::lock_guard lock(db_mutex_);
    sqlite3_stmt* stmt = nullptr;
    if (!db_ || sqlite3_prepare_v2(db_, "INSERT OR REPLACE INTO settings(key,value) VALUES(?,?)",
                                   -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, value.c_str(), -1, SQLITE_TRANSIENT);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

// Initialize holds db_mutex_ while installing the schema.
bool DbManager::ExecuteSchema() {
    const char* schema_sql = R"SQL(
        CREATE TABLE IF NOT EXISTS settings (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        );

        CREATE TABLE IF NOT EXISTS categories (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            sort_order INTEGER DEFAULT 0
        );

        CREATE TABLE IF NOT EXISTS websites (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            category_id INTEGER,
            name TEXT NOT NULL,
            url TEXT NOT NULL,
            FOREIGN KEY(category_id) REFERENCES categories(id) ON DELETE SET NULL
        );

        CREATE TABLE IF NOT EXISTS autofill_profiles (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            first_name TEXT NOT NULL,
            last_name TEXT NOT NULL,
            national_code_enc TEXT NOT NULL,
            mobile_enc TEXT NOT NULL,
            birth_date_enc TEXT,
            address_enc TEXT,
            postal_code_enc TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );

        CREATE TABLE IF NOT EXISTS application_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            level TEXT NOT NULL,
            message TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );
    )SQL";

    return sqlite3_exec(db_, schema_sql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool DbManager::SaveCustomerProfile(const CustomerProfile& profile) {
    std::lock_guard lock(db_mutex_);
    if (!db_) return false;

    auto nc_enc = DpapiCrypto::EncryptToBase64(profile.national_code);
    auto mob_enc = DpapiCrypto::EncryptToBase64(profile.mobile);
    auto bd_enc = DpapiCrypto::EncryptToBase64(profile.birth_date);
    auto addr_enc = DpapiCrypto::EncryptToBase64(profile.address);
    auto pc_enc = DpapiCrypto::EncryptToBase64(profile.postal_code);

    if (!nc_enc || !mob_enc || !bd_enc || !addr_enc || !pc_enc) {
        return false;
    }

    const char* sql = R"SQL(
        INSERT INTO autofill_profiles
            (first_name, last_name, national_code_enc, mobile_enc, birth_date_enc, address_enc, postal_code_enc)
        VALUES (?, ?, ?, ?, ?, ?, ?);
    )SQL";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, profile.first_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, profile.last_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, nc_enc->c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, mob_enc->c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, bd_enc->c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, addr_enc->c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, pc_enc->c_str(), -1, SQLITE_TRANSIENT);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}

std::vector<CustomerProfile> DbManager::ListCustomerProfiles() {
    std::lock_guard lock(db_mutex_);
    std::vector<CustomerProfile> results;
    if (!db_) return results;

    const char* sql = R"SQL(
        SELECT id, first_name, last_name, national_code_enc, mobile_enc,
               birth_date_enc, address_enc, postal_code_enc
        FROM autofill_profiles
        ORDER BY id DESC;
    )SQL";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return results;
    }

    auto read_col = [](sqlite3_stmt* s, int idx) -> std::string {
        const unsigned char* txt = sqlite3_column_text(s, idx);
        return txt ? reinterpret_cast<const char*>(txt) : "";
    };

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        CustomerProfile p;
        p.id = sqlite3_column_int(stmt, 0);
        p.first_name = read_col(stmt, 1);
        p.last_name = read_col(stmt, 2);
        p.national_code = DpapiCrypto::DecryptFromBase64(read_col(stmt, 3)).value_or("");
        p.mobile = DpapiCrypto::DecryptFromBase64(read_col(stmt, 4)).value_or("");
        p.birth_date = DpapiCrypto::DecryptFromBase64(read_col(stmt, 5)).value_or("");
        p.address = DpapiCrypto::DecryptFromBase64(read_col(stmt, 6)).value_or("");
        p.postal_code = DpapiCrypto::DecryptFromBase64(read_col(stmt, 7)).value_or("");
        results.push_back(std::move(p));
    }

    sqlite3_finalize(stmt);
    return results;
}

std::optional<CustomerProfile> DbManager::GetCustomerProfile(int id) {
    auto all = ListCustomerProfiles();
    for (const auto& item : all) {
        if (item.id == id) return item;
    }
    return std::nullopt;
}

bool DbManager::DeleteCustomerProfile(int id) {
    std::lock_guard lock(db_mutex_);
    if (!db_) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "DELETE FROM autofill_profiles WHERE id = ?;", -1, &stmt, nullptr) !=
        SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}

}  // namespace javan::db
