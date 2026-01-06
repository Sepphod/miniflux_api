#ifndef UI_MANAGER_HPP
#define UI_MANAGER_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp" // for Element
#include "miniflux_client.hpp"

namespace miniflux {

enum class FocusPane : std::int8_t { Categories, Feeds, Entries, EntryDetail };

class UIManager {
public:
    explicit UIManager(std::shared_ptr<MinifluxClient> client);

    // Run the interactive UI
    void run();

private:
    std::shared_ptr<MinifluxClient> client_;
    ftxui::ScreenInteractive screen_;

    // Data
    std::vector<Category> categories_;
    std::vector<Feed> feeds_;
    FeedCounters counters_;
    std::vector<Entry> current_entries_;

    // UI State
    FocusPane focus_pane_ = FocusPane::Categories;
    std::int32_t selected_category_ = 0;
    std::int32_t selected_feed_ = 0;
    std::int32_t selected_entry_ = 0;
    std::int32_t current_feed_id_ = 0;
    std::int32_t last_viewed_entry_id_ = -1; // Track last entry marked as read automatically
    bool loading_ = false;
    std::string status_message_;
    std::string error_message_;

    // Scrolling for detail view
    std::int32_t detail_scroll_offset_ = 0;

    // Background refresh
    std::atomic<bool> refresh_monitor_running_{false};
    std::unique_ptr<std::thread> refresh_monitor_thread_;

    // Methods
    void loadData();
    void refreshData();
    void checkAndApplyQueuedRefreshData();
    void startBackgroundRefreshMonitor();
    void stopBackgroundRefreshMonitor();
    void loadEntriesForFeed(std::int32_t feed_id);
    void loadEntriesForCategoryParallel(std::int32_t category_id);
    void markEntryAsRead(std::int32_t entry_id);
    void markCurrentEntryAsReadIfNeeded();
    void markAllAsRead();
    void toggleEntryBookmark(std::int32_t entry_id);

    // UI Components
    ftxui::Component createMainComponent();
    ftxui::Element renderCategoryPane();
    ftxui::Element renderFeedPane();
    ftxui::Element renderEntryPane();
    ftxui::Element renderEntryDetailPane();
    ftxui::Element renderHeader();
    static ftxui::Element renderFooter();
    ftxui::Element renderStatusBar();

    // Helpers
    std::vector<Feed> getFeedsForCategory(std::int32_t category_id);
    std::int32_t getUnreadCount(std::int32_t feed_id);
    std::int32_t getTotalUnread();
    static std::string formatDate(const std::string& iso_date);
    static std::string stripHtml(const std::string& html);
    Entry* getCurrentEntry();
};

} // namespace miniflux

#endif // UI_MANAGER_HPP
