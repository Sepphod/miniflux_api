#include "ui_manager.hpp"

#include <algorithm>
#include <format>
#include <regex>
#include <sstream>

#include "ftxui/component/component.hpp"
#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp"

using namespace ftxui;

namespace miniflux {

UIManager::UIManager(std::shared_ptr<MinifluxClient> client)
    : client_(std::move(client)), screen_(ScreenInteractive::Fullscreen()) {}

void UIManager::run() {
    // Load initial data
    loadData();

    // Start background refresh monitor to automatically apply queued data
    startBackgroundRefreshMonitor();

    // Create and run UI
    auto component = createMainComponent();
    screen_.Loop(component);

    // Stop background refresh monitor when UI exits
    stopBackgroundRefreshMonitor();
}

void UIManager::loadData() {
    loading_ = true;
    status_message_ = "Loading data (parallel)...";
    error_message_.clear();

    // Use parallel request for faster loading
    auto result = client_->getInitialDataParallel();

    if (!result) {
        error_message_ = result.error().message;
        loading_ = false;
        return;
    }

    // Extract data from parallel result
    categories_ = std::move(result->categories);
    feeds_ = std::move(result->feeds);
    counters_ = std::move(result->counters);

    loading_ = false;
    status_message_ = "Data loaded successfully";
}

void UIManager::refreshData() {
    // First, check if there's pre-fetched data from auto-refresh
    if (client_->hasQueuedRefreshData()) {
        auto data = client_->getQueuedRefreshData();

        categories_ = std::move(data.categories);
        feeds_ = std::move(data.feeds);
        counters_ = std::move(data.counters);

        status_message_ = "Data refreshed from auto-refresh cache";
        loading_ = false;
        return;
    }

    // Fallback: manually fetch if no cached data available
    loadData();
}

void UIManager::checkAndApplyQueuedRefreshData() {
    // Check for and apply queued refresh data from background auto-refresh
    // This can be called periodically or on-demand
    if (client_->hasQueuedRefreshData()) {
        auto data = client_->getQueuedRefreshData();

        categories_ = std::move(data.categories);
        feeds_ = std::move(data.feeds);
        counters_ = std::move(data.counters);

        status_message_ = "Background refresh applied";
    }
}

void UIManager::startBackgroundRefreshMonitor() {
    if (refresh_monitor_running_.load()) {
        return;
    }

    refresh_monitor_running_.store(true);
    refresh_monitor_thread_ = std::make_unique<std::thread>([this]() {
        while (refresh_monitor_running_.load()) {
            // Check for queued data every 2 seconds
            std::this_thread::sleep_for(std::chrono::seconds(2));

            if (client_->hasQueuedRefreshData()) {
                // Use screen_.Post() to safely update UI from background thread
                screen_.Post([this]() { checkAndApplyQueuedRefreshData(); });
            }
        }
    });
}

void UIManager::stopBackgroundRefreshMonitor() {
    if (!refresh_monitor_running_.load()) {
        return;
    }

    refresh_monitor_running_.store(false);

    if (refresh_monitor_thread_ && refresh_monitor_thread_->joinable()) {
        refresh_monitor_thread_->join();
    }

    refresh_monitor_thread_.reset();
}

void UIManager::loadEntriesForFeed(std::int32_t feed_id) {
    loading_ = true;
    status_message_ = "Loading entries (single feed)...";
    error_message_.clear();
    current_feed_id_ = feed_id;

    auto result = client_->getFeedEntries(feed_id, "unread", 100);
    if (!result) {
        error_message_ = result.error().message;
        loading_ = false;
        return;
    }

    current_entries_ = result.value().entries;
    selected_entry_ = 0;
    detail_scroll_offset_ = 0;
    loading_ = false;
    status_message_ = std::format("Loaded {} entries", current_entries_.size());
}

void UIManager::loadEntriesForCategoryParallel(std::int32_t category_id) {
    loading_ = true;
    status_message_ = "Loading entries (parallel - all feeds)...";
    error_message_.clear();
    current_feed_id_ = 0; // Reset since we're loading from multiple feeds

    // Get all feeds for this category
    auto feeds = getFeedsForCategory(category_id);
    if (feeds.empty()) {
        error_message_ = "No feeds in this category";
        loading_ = false;
        return;
    }

    // Extract feed IDs
    std::vector<std::int32_t> feed_ids;
    feed_ids.reserve(feeds.size());
    for (const auto& feed : feeds) {
        feed_ids.push_back(feed.id);
    }

    // Fetch entries from all feeds in parallel
    auto result = client_->getBatchFeedEntriesParallel(feed_ids, "unread", 100);
    if (!result) {
        error_message_ = result.error().message;
        loading_ = false;
        return;
    }

    // Combine all entries from all feeds
    current_entries_.clear();
    for (const auto& batch : *result) {
        for (const auto& entry : batch.entries.entries) {
            current_entries_.push_back(entry);
        }
    }

    // Sort by published date (newest first)
    std::ranges::sort(current_entries_, std::ranges::greater{}, &Entry::published_at);

    selected_entry_ = 0;
    detail_scroll_offset_ = 0;
    loading_ = false;
    status_message_ = std::format("Loaded {} entries from {} feeds (parallel)",
                                  current_entries_.size(), result->size());
}
void UIManager::markEntryAsRead(std::int32_t entry_id) {
    auto result = client_->updateEntries({entry_id}, "read");
    if (!result) {
        error_message_ = result.error().message;
        return;
    }

    // Update local state
    for (auto& entry : current_entries_) {
        if (entry.id == entry_id) {
            entry.status = "read";
            break;
        }
    }

    // Update counter
    if (counters_.unreads.contains(current_feed_id_)) {
        counters_.unreads[current_feed_id_]--;
        if (counters_.unreads[current_feed_id_] <= 0) {
            counters_.unreads.erase(current_feed_id_);
        }
    }

    status_message_ = "Entry marked as read";
}

void UIManager::markCurrentEntryAsReadIfNeeded() {
    Entry* entry = getCurrentEntry();
    if (entry == nullptr) {
        return;
    }

    // Only mark as read if:
    // 1. It's currently unread
    // 2. We haven't already marked it automatically
    if (entry->status == "unread" && entry->id != last_viewed_entry_id_) {
        last_viewed_entry_id_ = entry->id;
        markEntryAsRead(entry->id);
    }
}

void UIManager::markAllAsRead() {
    if (current_entries_.empty()) {
        return;
    }

    std::vector<std::int32_t> entry_ids;
    for (const auto& entry : current_entries_) {
        if (entry.status == "unread") {
            entry_ids.push_back(entry.id);
        }
    }

    if (entry_ids.empty()) {
        status_message_ = "No unread entries";
        return;
    }

    loading_ = true;
    auto result = client_->updateEntries(entry_ids, "read");
    if (!result) {
        error_message_ = result.error().message;
        loading_ = false;
        return;
    }

    // Update local state
    for (auto& entry : current_entries_) {
        entry.status = "read";
    }

    // Update counter
    counters_.unreads[current_feed_id_] = 0;

    loading_ = false;
    status_message_ = std::format("Marked {} entries as read", entry_ids.size());
}

void UIManager::toggleEntryBookmark(std::int32_t entry_id) {
    auto result = client_->toggleEntryBookmark(entry_id);
    if (!result) {
        error_message_ = result.error().message;
        return;
    }

    // Update local state
    for (auto& entry : current_entries_) {
        if (entry.id == entry_id) {
            entry.starred = !entry.starred;
            status_message_ = entry.starred ? "Entry bookmarked" : "Bookmark removed";
            break;
        }
    }
}

std::vector<Feed> UIManager::getFeedsForCategory(std::int32_t category_id) {
    std::vector<Feed> result;
    for (const auto& feed : feeds_) {
        if (feed.category.id == category_id) {
            result.push_back(feed);
        }
    }
    return result;
}

std::int32_t UIManager::getUnreadCount(std::int32_t feed_id) {
    if (counters_.unreads.contains(feed_id)) {
        return counters_.unreads[feed_id];
    }
    return 0;
}

std::int32_t UIManager::getTotalUnread() {
    std::int32_t total = 0;
    for (const auto& [_, count] : counters_.unreads) {
        total += count;
    }
    return total;
}

std::string UIManager::formatDate(const std::string& iso_date) {
    if (iso_date.empty()) {
        return "Unknown";
    }

    if (iso_date.length() >= 10) {
        return iso_date.substr(0, 10);
    }

    return iso_date;
}

Entry* UIManager::getCurrentEntry() {
    if (selected_entry_ >= 0 && selected_entry_ < static_cast<int>(current_entries_.size())) {
        return &current_entries_[selected_entry_];
    }
    return nullptr;
}

Element UIManager::renderHeader() {
    return vbox(
        {text("Miniflux Terminal Client") | bold | center, separator(),
         hbox({text("Total Unread: ") | bold,
               text(std::to_string(getTotalUnread())) | color(Color::Green) | bold, text(" | "),
               text("Categories: ") | bold, text(std::to_string(categories_.size())), text(" | "),
               text("Feeds: ") | bold, text(std::to_string(feeds_.size())), text(" | "),
               text("Entries: ") | bold, text(std::to_string(current_entries_.size()))}) |
             center,
         separator()});
}

Element UIManager::renderFooter() {
    auto help = hbox({text("[Tab] Switch Pane  ") | dim, text("[↑↓] Navigate  ") | dim,
                      text("[Enter] Select  ") | dim, text("[P] Parallel Load  ") | dim,
                      text("[Space] Mark Read  ") | dim, text("[s] Star  ") | dim,
                      text("[a] Mark All Read  ") | dim, text("[r] Refresh  ") | dim,
                      text("[q] Quit") | dim});

    return vbox({separator(), help | center});
}

Element UIManager::renderStatusBar() {
    if (!error_message_.empty()) {
        return hbox({text("❌ Error: ") | color(Color::Red) | bold,
                     text(error_message_) | color(Color::Red)});
    }

    if (loading_) {
        return text("⏳ Loading...") | color(Color::Yellow);
    }

    if (!status_message_.empty()) {
        return text("✓ " + status_message_) | color(Color::Green);
    }

    return text("");
}

Element UIManager::renderCategoryPane() {
    Elements items;

    bool is_focused = (focus_pane_ == FocusPane::Categories);

    items.push_back(text("CATEGORIES") | bold | underlined |
                    (is_focused ? color(Color::Cyan) : color(Color::White)));
    items.push_back(separator());

    for (size_t i = 0; i < categories_.size(); ++i) {
        const auto& cat = categories_[i];

        bool is_selected = (static_cast<int>(i) == selected_category_);

        auto category_feeds = getFeedsForCategory(cat.id);
        int total_unread = 0;
        for (const auto& feed : category_feeds) {
            total_unread += getUnreadCount(feed.id);
        }

        std::string unread_str = total_unread > 0 ? std::format(" [{}]", total_unread) : "";

        auto item_text = hbox(
            {text(is_selected && is_focused ? "► " : "  "), text("📁 "), text(cat.title),
             text(unread_str) | color(total_unread > 0 ? Color::GreenLight : Color::GrayDark)});

        if (is_selected && is_focused) {
            items.push_back(item_text | bgcolor(Color::Blue) | bold);
        } else if (is_selected) {
            items.push_back(item_text | bold);
        } else {
            items.push_back(item_text);
        }
    }

    return vbox(std::move(items)) | frame | size(WIDTH, EQUAL, 25) |
           (is_focused ? border : borderLight);
}

Element UIManager::renderFeedPane() {
    Elements items;

    bool is_focused = (focus_pane_ == FocusPane::Feeds);

    items.push_back(text("FEEDS") | bold | underlined |
                    (is_focused ? color(Color::Cyan) : color(Color::White)));
    items.push_back(separator());

    if (selected_category_ < 0 || selected_category_ >= static_cast<int>(categories_.size())) {
        items.push_back(text("Select a category") | dim | center);
    } else {
        auto category_feeds = getFeedsForCategory(categories_[selected_category_].id);

        if (category_feeds.empty()) {
            items.push_back(text("No feeds") | dim | center);
        } else {
            for (size_t i = 0; i < category_feeds.size(); ++i) {
                const auto& feed = category_feeds[i];

                bool is_selected = (static_cast<int>(i) == selected_feed_);

                // Get unread and read counts
                std::int32_t unread = getUnreadCount(feed.id);
                std::int32_t read = 0;
                if (counters_.reads.contains(feed.id)) {
                    read = counters_.reads[feed.id];
                }

                std::string status_icon = feed.disabled ? "⏸️  " : "📰 ";

                // Build the feed line with counts
                // Format: "Fefes Blog (23/42)"
                auto feed_line =
                    hbox({text(is_selected && is_focused ? "► " : "  "), text(status_icon),
                          text(feed.title) | (feed.disabled ? dim : nothing), text(" "),
                          // Unread count in green/cyan
                          text("(") | dim,
                          text(std::to_string(unread)) |
                              color(unread > 0 ? Color::GreenLight : Color::GrayDark) | bold,
                          text("/") | dim,
                          // Total (read) count in gray
                          text(std::to_string(read)) | color(Color::GrayDark), text(")") | dim});

                if (is_selected && is_focused) {
                    items.push_back(feed_line | bgcolor(Color::Blue) | bold);
                } else if (is_selected) {
                    items.push_back(feed_line | bold);
                } else {
                    items.push_back(feed_line);
                }
            }
        }
    }

    return vbox(std::move(items)) | frame | size(WIDTH, EQUAL, 40) | // Etwas breiter für die Zähler
           (is_focused ? border : borderLight);
}

Element UIManager::renderEntryPane() {
    Elements items;

    bool is_focused = (focus_pane_ == FocusPane::Entries);

    items.push_back(text("ENTRIES") | bold | underlined |
                    (is_focused ? color(Color::Cyan) : color(Color::White)));
    items.push_back(separator());

    if (current_entries_.empty()) {
        items.push_back(text("No entries") | dim | center);
        items.push_back(text("Select a feed") | dim | center);
    } else {
        for (size_t i = 0; i < current_entries_.size(); ++i) {
            const auto& entry = current_entries_[i];

            bool is_selected = (static_cast<int>(i) == selected_entry_);
            bool is_read = (entry.status == "read");

            std::string status_icon = is_read ? "✓ " : "● ";
            std::string bookmark_icon = entry.starred ? "⭐ " : "";

            // Truncate title if too long
            std::string title = entry.title;
            if (title.length() > 40) {
                title = title.substr(0, 37) + "...";
            }

            auto title_line =
                hbox({text(is_selected && is_focused ? "► " : "  "),
                      text(status_icon) | color(is_read ? Color::GrayDark : Color::GreenLight),
                      text(bookmark_icon), text(title) | (is_read ? dim : nothing)});

            if (is_selected && is_focused) {
                items.push_back(title_line | bgcolor(Color::Blue) | bold);
            } else if (is_selected) {
                items.push_back(title_line | bold);
            } else {
                items.push_back(title_line);
            }
        }
    }

    return vbox(std::move(items)) | frame | size(WIDTH, EQUAL, 45) |
           (is_focused ? border : borderLight);
}

Element UIManager::renderEntryDetailPane() {
    Elements items;

    bool is_focused = (focus_pane_ == FocusPane::EntryDetail);

    items.push_back(text("ENTRY DETAIL") | bold | underlined |
                    (is_focused ? color(Color::Cyan) : color(Color::White)));
    items.push_back(separator());

    Entry* entry = getCurrentEntry();

    if (entry == nullptr) {
        items.push_back(text("No entry selected") | dim | center);
    } else {
        // Title with word wrap - explicit width constraint
        items.push_back(paragraph(entry->title) | bold | color(Color::Yellow) |
                        size(WIDTH, LESS_THAN, 120));
        items.push_back(separator());

        // Metadata
        items.push_back(
            hbox({text("📅 "), text(formatDate(entry->published_at)) | dim, text("  |  "),
                  text("⏱️  "), text(std::format("{}min", entry->reading_time)) | dim}));

        items.push_back(
            hbox({text("✍️  "), text(entry->author.empty() ? "Unknown" : entry->author) | dim}));

        items.push_back(
            hbox({text("📊 "),
                  text(entry->status == "read" ? "Read" : "Unread") |
                      color(entry->status == "read" ? Color::GrayDark : Color::GreenLight),
                  text("  |  "),
                  text(entry->starred ? "⭐ Starred" : "☆ Not starred") |
                      color(entry->starred ? Color::Yellow : Color::GrayDark)}));

        items.push_back(separator());

        // URL with word wrap and width constraint
        items.push_back(text("🔗 Link:"));
        items.push_back(paragraph(entry->url) | color(Color::Cyan) | dim |
                        size(WIDTH, LESS_THAN, 120));

        items.push_back(separator());
        items.push_back(text("📄 Content:") | bold);
        items.push_back(separator());

        // Content with proper word wrap
        if (!entry->content.empty()) {
            std::string content = stripHtml(entry->content);

            // Split into paragraphs at double newlines
            std::vector<std::string> paragraphs_vec;
            std::string current_paragraph;

            for (char c : content) {
                if (c == '\n') {
                    if (!current_paragraph.empty() && current_paragraph.back() == '\n') {
                        // Double newline - end paragraph
                        if (!current_paragraph.empty()) {
                            current_paragraph.pop_back();
                            if (!current_paragraph.empty()) {
                                paragraphs_vec.push_back(current_paragraph);
                            }
                            current_paragraph.clear();
                        }
                    } else {
                        current_paragraph += c;
                    }
                } else {
                    current_paragraph += c;
                }
            }

            // Add last paragraph
            if (!current_paragraph.empty()) {
                while (!current_paragraph.empty() &&
                       (current_paragraph.back() == '\n' || current_paragraph.back() == ' ')) {
                    current_paragraph.pop_back();
                }
                if (!current_paragraph.empty()) {
                    paragraphs_vec.push_back(current_paragraph);
                }
            }

            // Render each paragraph with width constraint
            for (size_t i = 0; i < paragraphs_vec.size(); ++i) {
                const auto& para = paragraphs_vec[i];

                if (para.empty() || para == "\n") {
                    continue;
                }

                // Apply paragraph with explicit width limit
                // This ensures text wraps within the available space
                items.push_back(paragraph(para) | size(WIDTH, LESS_THAN, 120) | flex_shrink);

                if (i < paragraphs_vec.size() - 1) {
                    items.push_back(text(""));
                }
            }

        } else {
            items.push_back(text("No content available") | dim | center);
        }

        // Add some padding at the bottom
        items.push_back(text(""));
        items.push_back(separator());
        items.push_back(
            paragraph("[↑↓ Scroll | PgUp/PgDn Fast Scroll | Space Mark Read | s Star | q Quit]") |
            dim | center | size(WIDTH, LESS_THAN, 120));
    }

    // Wrap everything in a container with max width
    auto content = vbox(std::move(items));

    return content | frame | flex | (is_focused ? border : borderLight) |
           focusPositionRelative(0.0F, static_cast<float>(detail_scroll_offset_)) | yframe;
}

std::string UIManager::stripHtml(const std::string& html) {
    std::string result = html;

    // Replace <br>, <br/>, </p>, </div> with newlines
    std::regex br_regex("<br\\s*/?>", std::regex::icase);
    result = std::regex_replace(result, br_regex, "\n");

    std::regex p_end_regex("</p>", std::regex::icase);
    result = std::regex_replace(result, p_end_regex, "\n\n");

    std::regex div_end_regex("</div>", std::regex::icase);
    result = std::regex_replace(result, div_end_regex, "\n");

    std::regex h_end_regex("</h[1-6]>", std::regex::icase);
    result = std::regex_replace(result, h_end_regex, "\n\n");

    // Remove all other HTML tags
    std::regex tag_regex("<[^>]*>");
    result = std::regex_replace(result, tag_regex, "");

    // Decode common HTML entities
    std::regex nbsp("&nbsp;");
    result = std::regex_replace(result, nbsp, " ");

    std::regex amp("&amp;");
    result = std::regex_replace(result, amp, "&");

    std::regex lt("&lt;");
    result = std::regex_replace(result, lt, "<");

    std::regex gt("&gt;");
    result = std::regex_replace(result, gt, ">");

    std::regex quot("&quot;");
    result = std::regex_replace(result, quot, "\"");

    std::regex apos("&#39;");
    result = std::regex_replace(result, apos, "'");

    std::regex rsquo("&rsquo;");
    result = std::regex_replace(result, rsquo, "'");

    std::regex lsquo("&lsquo;");
    result = std::regex_replace(result, lsquo, "'");

    std::regex rdquo("&rdquo;");
    result = std::regex_replace(result, rdquo, "\"");

    std::regex ldquo("&ldquo;");
    result = std::regex_replace(result, ldquo, "\"");

    std::regex mdash("&mdash;");
    result = std::regex_replace(result, mdash, "—");

    std::regex ndash("&ndash;");
    result = std::regex_replace(result, ndash, "–");

    // Clean up excessive whitespace but preserve paragraph breaks
    std::regex multiple_spaces("  +");
    result = std::regex_replace(result, multiple_spaces, " ");

    // Clean up multiple newlines (more than 2)
    std::regex multiple_newlines("\n\n\n+");
    result = std::regex_replace(result, multiple_newlines, "\n\n");

    // Trim leading/trailing whitespace from each line
    std::istringstream stream(result);
    std::string line;
    std::ostringstream cleaned;
    bool first = true;

    while (std::getline(stream, line)) {
        // Trim line
        size_t start = line.find_first_not_of(" \t\r");
        size_t end = line.find_last_not_of(" \t\r");

        if (start != std::string::npos && end != std::string::npos) {
            if (!first) {
                cleaned << "\n";
            }
            cleaned << line.substr(start, end - start + 1);
            first = false;
        } else if (!line.empty()) {
            // Empty line (just whitespace)
            if (!first) {
                cleaned << "\n";
            }
            first = false;
        }
    }

    return cleaned.str();
}

Component UIManager::createMainComponent() {
    auto component = Renderer([this] {
        return vbox({renderHeader(),
                     hbox({renderCategoryPane(), renderFeedPane(), renderEntryPane(),
                           renderEntryDetailPane()}) |
                         flex,
                     separator(), renderStatusBar(), renderFooter()});
    });

    // Add keyboard handlers
    component |= CatchEvent([this](const Event& event) {
        // Quit
        if (event == Event::Character('q') || event == Event::Character('Q')) {
            screen_.ExitLoopClosure()();
            return true;
        }

        // Refresh
        if (event == Event::Character('r') || event == Event::Character('R')) {
            refreshData();
            return true;
        }

        // Switch panes with Tab
        if (event == Event::Tab) {
            switch (focus_pane_) {
                case FocusPane::Categories:
                    focus_pane_ = FocusPane::Feeds;
                    break;
                case FocusPane::Feeds:
                    focus_pane_ = FocusPane::Entries;
                    break;
                case FocusPane::Entries:
                    focus_pane_ = FocusPane::EntryDetail;
                    markCurrentEntryAsReadIfNeeded();
                    break;
                case FocusPane::EntryDetail:
                    focus_pane_ = FocusPane::Categories;
                    break;
            }
            return true;
        }

        // Navigation based on current pane
        if (event == Event::ArrowUp) {
            switch (focus_pane_) {
                case FocusPane::Categories:
                    if (selected_category_ > 0) {
                        selected_category_--;
                        selected_feed_ = 0;
                        current_entries_.clear();
                    }
                    break;
                case FocusPane::Feeds:
                    if (selected_feed_ > 0) {
                        selected_feed_--;
                    }
                    break;
                case FocusPane::Entries:
                    if (selected_entry_ > 0) {
                        selected_entry_--;
                    }
                    break;
                case FocusPane::EntryDetail:
                    if (detail_scroll_offset_ > 0) {
                        detail_scroll_offset_--;
                    }
                    break;
            }
            return true;
        }

        if (event == Event::ArrowDown) {
            switch (focus_pane_) {
                case FocusPane::Categories:
                    if (selected_category_ < static_cast<int>(categories_.size()) - 1) {
                        selected_category_++;
                        selected_feed_ = 0;
                        current_entries_.clear();
                    }
                    break;
                case FocusPane::Feeds: {
                    auto feeds = getFeedsForCategory(categories_[selected_category_].id);
                    if (selected_feed_ < static_cast<int>(feeds.size()) - 1) {
                        selected_feed_++;
                    }
                    break;
                }
                case FocusPane::Entries:
                    if (selected_entry_ < static_cast<int>(current_entries_.size()) - 1) {
                        selected_entry_++;
                    }
                    break;
                case FocusPane::EntryDetail:
                    detail_scroll_offset_++;
                    break;
            }
            return true;
        }

        // Enter - Load entries for selected feed
        if (event == Event::Return) {
            if (focus_pane_ == FocusPane::Feeds) {
                if (selected_category_ >= 0 &&
                    selected_category_ < static_cast<int>(categories_.size())) {
                    auto feeds = getFeedsForCategory(categories_[selected_category_].id);
                    if (selected_feed_ >= 0 && selected_feed_ < static_cast<int>(feeds.size())) {
                        loadEntriesForFeed(feeds[selected_feed_].id);
                        focus_pane_ = FocusPane::Entries;
                    }
                }
            }
            return true;
        }

        // P - Load all entries from current category in parallel
        if (event == Event::Character('P') || event == Event::Character('p')) {
            if (focus_pane_ == FocusPane::Categories || focus_pane_ == FocusPane::Feeds) {
                if (selected_category_ >= 0 &&
                    selected_category_ < static_cast<int>(categories_.size())) {
                    loadEntriesForCategoryParallel(categories_[selected_category_].id);
                    focus_pane_ = FocusPane::Entries;
                }
            }
            return true;
        }

        // Space - Mark as read
        if (event == Event::Character(' ')) {
            if (focus_pane_ == FocusPane::Entries || focus_pane_ == FocusPane::EntryDetail) {
                Entry* entry = getCurrentEntry();
                if (entry) {
                    markEntryAsRead(entry->id);
                }
            }
            return true;
        }

        // s - Toggle star
        if (event == Event::Character('s') || event == Event::Character('S')) {
            if (focus_pane_ == FocusPane::Entries || focus_pane_ == FocusPane::EntryDetail) {
                Entry* entry = getCurrentEntry();
                if (entry) {
                    toggleEntryBookmark(entry->id);
                }
            }
            return true;
        }

        // a - Mark all as read
        if (event == Event::Character('a') || event == Event::Character('A')) {
            if (focus_pane_ == FocusPane::Entries || focus_pane_ == FocusPane::EntryDetail) {
                markAllAsRead();
            }
            return true;
        }

        // Scrolling in detail pane (with Page Up/Down support)
        if (event == Event::PageUp) {
            if (focus_pane_ == FocusPane::EntryDetail) {
                detail_scroll_offset_ = std::max(0, detail_scroll_offset_ - 10);
                return true;
            }
        }

        if (event == Event::PageDown) {
            if (focus_pane_ == FocusPane::EntryDetail) {
                detail_scroll_offset_ += 10;
                return true;
            }
        }

        if (event == Event::Home) {
            if (focus_pane_ == FocusPane::EntryDetail) {
                detail_scroll_offset_ = 0;
                return true;
            }
        }
        return false;
    });

    return component;
}

} // namespace miniflux