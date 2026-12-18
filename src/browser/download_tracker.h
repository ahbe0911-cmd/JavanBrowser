#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "include/cef_download_handler.h"
#include "include/cef_parser.h"
#include "include/cef_values.h"

namespace downloads {
// Only the UI thread touches this map. CefDownloadItem itself expires at callback return.
class Tracker {
    struct Row {
        int source = 0;
        std::string name;
        std::string state;
        double bytes = 0, total = 0, speed = 0;
        int percent = -1;
        CefRefPtr<CefDownloadItemCallback> control;
        bool Active() const { return state == "running" || state == "paused"; }
    };
    std::map<uint32_t, Row> rows_;

public:
    void Update(int source, CefRefPtr<CefDownloadItem> item,
                CefRefPtr<CefDownloadItemCallback> control) {
        if (!item || !item->IsValid()) return;
        auto& row = rows_[item->GetId()];
        row.source = source;
        std::string name = item->GetFullPath().ToString();
        if (name.empty()) name = item->GetSuggestedFileName().ToString();
        if (!name.empty()) {
            const auto slash = name.find_last_of("/\\");
            if (slash != std::string::npos) name.erase(0, slash + 1);
            if (!item->IsComplete() && name.ends_with(".crdownload"))
                name.resize(name.size() - 11);
            if (!name.empty()) row.name = name;
        }
        row.state = item->IsComplete() ? "complete" : item->IsCanceled() ? "canceled" :
                    item->IsInterrupted() ? "interrupted" : item->IsPaused() ? "paused" : "running";
        row.control = row.Active() || row.state == "interrupted" ? control : nullptr;
        row.bytes = static_cast<double>(item->GetReceivedBytes());
        row.total = static_cast<double>(item->GetTotalBytes());
        row.speed = row.state == "running" ? static_cast<double>(item->GetCurrentSpeed()) : 0;
        row.percent = item->IsComplete() ? 100 : item->GetPercentComplete();
    }

    bool HasActive(int source = -1) const {
        for (const auto& [id, row] : rows_)
            if (row.Active() && (source < 0 || row.source == source)) return true;
        return false;
    }

    void CancelActive(int source = -1) {
        std::vector<CefRefPtr<CefDownloadItemCallback>> pending;
        for (auto& [id, row] : rows_) {
            if (row.Active() && row.control && (source < 0 || source == row.source)) {
                pending.push_back(row.control);
                row.state = "canceled";
                row.speed = 0;
                row.control = nullptr;
            }
        }
        for (const auto& callback : pending) callback->Cancel();
    }

    void Command(const std::string& action, uint32_t id) {
        if (action == "clear") {
            std::erase_if(rows_, [](const auto& pair) { return !pair.second.Active(); });
            return;
        }
        auto it = rows_.find(id);
        if (it == rows_.end()) return;
        const auto& row = it->second;
        auto callback = row.control;
        if (!callback) return;
        if (action == "pause" && row.state == "running") callback->Pause();
        else if (action == "resume" && (row.state == "paused" || row.state == "interrupted"))
            callback->Resume();
        else if (action == "cancel" && row.Active()) callback->Cancel();
    }

    CefString Snapshot() const {
        auto list = CefListValue::Create();
        list->SetSize(rows_.size());
        size_t pos = 0;
        for (auto it = rows_.rbegin(); it != rows_.rend(); ++it) {
            const auto& row = it->second;
            auto entry = CefDictionaryValue::Create();
            entry->SetDouble("id", static_cast<double>(it->first));
            entry->SetString("name", row.name);
            entry->SetString("state", row.state);
            entry->SetDouble("bytes", row.bytes);
            entry->SetDouble("total", row.total);
            entry->SetDouble("speed", row.speed);
            entry->SetInt("percent", row.percent);
            list->SetDictionary(pos++, entry);
        }
        auto data = CefValue::Create();
        data->SetList(list);
        return CefWriteJSON(data, JSON_WRITER_DEFAULT);
    }
};
}  // namespace downloads
