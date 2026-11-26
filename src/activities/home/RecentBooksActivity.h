#pragma once
#include <I18n.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "RecentBooksStore.h"
#include "activities/Activity.h"
#include "activities/reader/FinishedBooksIndex.h"
#include "activities/reader/GlobalReadingStats.h"
#include "util/ButtonNavigator.h"

class RecentBooksActivity final : public Activity {
 private:
  ButtonNavigator buttonNavigator;

  size_t selectorIndex = 0;

  // Set when a long-press has fired; input is swallowed until Confirm is released
  // again so the release doesn't also open the book.
  bool longPressFired = false;

  // Tabs: recently opened books, finished books, and an overall stats summary.
  // Hold the previous/next buttons to switch tabs (same convention as Settings).
  enum class Tab : uint8_t { Recent = 0, Finished, Stats, Count };
  Tab currentTab = Tab::Recent;

  // Recent tab state
  std::vector<RecentBook> recentBooks;
  // Per-row subtitle ("author · 42% · 3h 10m"), built once at load time so
  // rendering never touches the SD card.
  std::vector<std::string> recentSubtitles;

  // Finished tab state. finishedPaths[i] is empty when the book is no longer
  // in the recents store (it can still be listed, just not opened from here).
  std::vector<FinishedBookEntry> finishedBooks;
  std::vector<std::string> finishedPaths;
  std::vector<std::string> finishedSubtitles;

  // Stats tab state
  GlobalReadingStats globalStats;
  std::vector<std::pair<std::string, std::string>> statRows;

  int currentListSize() const;
  void switchTab(int delta);
  void loadFinishedBooks();
  void loadStats();
  void openStatsDetails();

  // Data loading
  void loadRecentBooks();
  void reloadAfterBookAction();

  void promptDeleteBook(const RecentBook& book);
  // Show an OK/Cancel prompt to remove the given book from the Recent Books list.
  void promptRemoveBook(const std::string& path, const std::string& title);
  void showBookActionMenu(size_t bookIndex, bool ignoreInitialConfirmRelease = false);

 public:
  // initialTab: 0 = Recent, 1 = Finished, 2 = Stats.
  explicit RecentBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, uint8_t initialTab = 0)
      : Activity("RecentBooks", renderer, mappedInput),
        currentTab(initialTab < static_cast<uint8_t>(Tab::Count) ? static_cast<Tab>(initialTab) : Tab::Recent) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};
