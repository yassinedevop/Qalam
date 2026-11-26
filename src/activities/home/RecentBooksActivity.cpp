#include "RecentBooksActivity.h"

#include <Arduino.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <memory>

#include "BookActions.h"
#include "FileBrowserActionActivity.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "SdCardFontSystem.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/BookStatsActivity.h"
#include "activities/reader/EpubReaderActivity.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "components/CompactHeader.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr size_t MAX_LIST_RECENT_BOOKS = 10;
// Hold threshold for the long-press action menu (firmware convention).
constexpr unsigned long LONG_PRESS_MS = 1000;
constexpr char kSep[] = " \xC2\xB7 ";  // " · "

uint64_t pathKey(const std::string& path) {
  // Must match FinishedBooksIndex's FNV-1a key.
  uint64_t hash = 14695981039346656037ull;
  for (const unsigned char c : path) {
    hash ^= c;
    hash *= 1099511628211ull;
  }
  return hash;
}

std::string bookCachePath(const std::string& path) {
  if (FsHelpers::hasEpubExtension(path)) return Epub::cachePathForFilePath(path, "/.crosspoint");
  if (FsHelpers::hasXtcExtension(path)) return "/.crosspoint/xtc_" + std::to_string(std::hash<std::string>{}(path));
  if (FsHelpers::hasTxtExtension(path) || FsHelpers::hasMarkdownExtension(path)) {
    return "/.crosspoint/txt_" + std::to_string(std::hash<std::string>{}(path));
  }
  return "";
}

void appendPart(std::string& out, const std::string& part) {
  if (part.empty()) return;
  if (!out.empty()) out += kSep;
  out += part;
}

std::string durationText(const uint32_t seconds) {
  char buf[24];
  BookReadingStats::formatDuration(seconds, buf, sizeof(buf));
  return buf;
}

std::string dateText(const ReadingStatsDate& date) {
  if (!date.isValid()) return "";
  char buf[32];
  formatReadingStatsShortDate(date, buf, sizeof(buf));
  return std::string(buf) + " " + std::to_string(date.year);
}
}  // namespace

void RecentBooksActivity::loadRecentBooks() {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(std::min(books.size(), MAX_LIST_RECENT_BOOKS));

  for (const auto& book : books) {
    if (recentBooks.size() >= MAX_LIST_RECENT_BOOKS) {
      break;
    }
    if (RecentBooksStore::isMissing(book)) {
      continue;
    }
    recentBooks.push_back(book);
  }

  recentSubtitles.clear();
  recentSubtitles.reserve(recentBooks.size());
  for (const auto& book : recentBooks) {
    // Progress and time first so they survive truncation on narrow screens.
    std::string subtitle = RecentBookProgress::formatPercent(RecentBookProgress::loadPercent(book));
    const std::string cachePath = bookCachePath(book.path);
    if (!cachePath.empty()) {
      const BookReadingStats stats = BookReadingStats::load(cachePath);
      if (stats.totalReadingSeconds > 0) appendPart(subtitle, durationText(stats.totalReadingSeconds));
    }
    appendPart(subtitle, book.author);
    recentSubtitles.push_back(std::move(subtitle));
  }
}

void RecentBooksActivity::loadFinishedBooks() {
  finishedBooks = FinishedBooksIndex::load();
  finishedPaths.assign(finishedBooks.size(), std::string{});
  finishedSubtitles.clear();
  finishedSubtitles.reserve(finishedBooks.size());

  const auto& allRecents = RECENT_BOOKS.getBooks();
  for (size_t i = 0; i < finishedBooks.size(); ++i) {
    const auto& entry = finishedBooks[i];
    for (const auto& book : allRecents) {
      if (pathKey(book.path) == entry.pathKey && !RecentBooksStore::isMissing(book)) {
        finishedPaths[i] = book.path;
        break;
      }
    }
    std::string subtitle = dateText(entry.finishedDate);
    if (entry.totalReadingSeconds > 0) appendPart(subtitle, durationText(entry.totalReadingSeconds));
    appendPart(subtitle, entry.author);
    finishedSubtitles.push_back(std::move(subtitle));
  }
}

void RecentBooksActivity::loadStats() {
  globalStats = GlobalReadingStats::load();
  statRows.clear();

  ReadingStatsDateTime now;
  const bool haveToday = getCurrentLocalReadingStatsDateTime(now);
  const uint16_t currentStreak = globalStats.currentReadingStreak(haveToday ? &now.date : nullptr);
  const uint16_t longestStreak = globalStats.displayLongestReadingStreak();
  const uint32_t booksRead = std::max<uint32_t>(globalStats.completedBooks, finishedBooks.size());

  statRows.emplace_back(tr(STR_STATS_TIME_LBL), durationText(globalStats.totalReadingSeconds));
  statRows.emplace_back(tr(STR_STATS_COMPLETED_LBL), std::to_string(booksRead));
  statRows.emplace_back(tr(STR_STATS_PAGES_LBL), std::to_string(globalStats.totalPagesTurned));
  statRows.emplace_back(tr(STR_STATS_SESSIONS_LBL), std::to_string(globalStats.totalSessions));
  if (globalStats.totalSessions > 0) {
    statRows.emplace_back(tr(STR_STATS_AVG_SESSION_LBL),
                          durationText(globalStats.totalReadingSeconds / globalStats.totalSessions));
  }
  statRows.emplace_back(tr(STR_STATS_READING_STREAK_LBL), std::to_string(currentStreak));
  statRows.emplace_back(tr(STR_STATS_LONGEST_STREAK_LBL), std::to_string(longestStreak));
  statRows.emplace_back(tr(STR_STATS_MORE_DETAILS), "");
}

int RecentBooksActivity::currentListSize() const {
  switch (currentTab) {
    case Tab::Recent:
      return static_cast<int>(recentBooks.size());
    case Tab::Finished:
      return static_cast<int>(finishedBooks.size());
    case Tab::Stats:
      return static_cast<int>(statRows.size());
    case Tab::Count:
      break;
  }
  return 0;
}

void RecentBooksActivity::switchTab(const int delta) {
  constexpr int count = static_cast<int>(Tab::Count);
  currentTab = static_cast<Tab>((static_cast<int>(currentTab) + delta + count) % count);
  selectorIndex = 0;
  requestUpdate();
}

void RecentBooksActivity::openStatsDetails() {
  startActivityForResult(
      std::make_unique<BookStatsActivity>(renderer, mappedInput, std::string(tr(STR_READING_STATS)), std::string{},
                                          BookReadingStats{}, -1.0f, false, 0, globalStats, false),
      [this](const ActivityResult&) {
        mappedInput.suppressNextConfirmRelease();
        loadFinishedBooks();
        loadStats();
        requestUpdate(true);
      });
}

void RecentBooksActivity::onEnter() {
  Activity::onEnter();

  // Prune entries whose backing files are gone; this is one of two interaction
  // points where the persistent store gets cleaned (the other is addBook).
  if (RECENT_BOOKS.pruneMissing()) {
    RECENT_BOOKS.saveToFile();
  }

  // Load data
  loadRecentBooks();
  loadFinishedBooks();
  loadStats();
  sdFontSystem.ensureUiMetadataFontLoadedIfNeeded(renderer, RECENT_BOOKS.anyHasCjkText());

  selectorIndex = 0;
  requestUpdate();
}

void RecentBooksActivity::onExit() {
  Activity::onExit();
  sdFontSystem.releaseLoadedFont(renderer);
  sdFontSystem.releaseRegistry();
  recentBooks.clear();
  recentSubtitles.clear();
  finishedBooks.clear();
  finishedPaths.clear();
  finishedSubtitles.clear();
  statRows.clear();
}

void RecentBooksActivity::loop() {
  // After a long-press has fired, swallow input until Confirm is physically released
  // (so the release doesn't also open the book; re-arm only once the button is up).
  if (longPressFired) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Confirm)) {
      longPressFired = false;
    }
    return;
  }

  const int listSize = currentListSize();

  // Long-press Confirm on a recent book: open the same action menu shape used by File Browser.
  if (currentTab == Tab::Recent && !recentBooks.empty() && selectorIndex < recentBooks.size() &&
      mappedInput.isPressed(MappedInputManager::Button::Confirm) && mappedInput.getHeldTime() >= LONG_PRESS_MS) {
    longPressFired = true;
    showBookActionMenu(selectorIndex, true);
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) && static_cast<int>(selectorIndex) < listSize) {
    switch (currentTab) {
      case Tab::Recent:
        LOG_DBG("RBA", "Selected recent book: %s", recentBooks[selectorIndex].path.c_str());
        onSelectBook(recentBooks[selectorIndex].path);
        return;
      case Tab::Finished:
        if (!finishedPaths[selectorIndex].empty()) {
          onSelectBook(finishedPaths[selectorIndex]);
          return;
        }
        break;
      case Tab::Stats:
        openStatsDetails();
        return;
      case Tab::Count:
        break;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
    return;
  }

  // Short press moves through the list; holding previous/next switches tabs.
  buttonNavigator.onNextRelease([this, listSize] {
    if (listSize == 0) return;
    selectorIndex = ButtonNavigator::nextIndex(static_cast<int>(selectorIndex), listSize);
    requestUpdate();
  });

  buttonNavigator.onPreviousRelease([this, listSize] {
    if (listSize == 0) return;
    selectorIndex = ButtonNavigator::previousIndex(static_cast<int>(selectorIndex), listSize);
    requestUpdate();
  });

  buttonNavigator.onNextContinuous([this] { switchTab(1); });
  buttonNavigator.onPreviousContinuous([this] { switchTab(-1); });
}

void RecentBooksActivity::reloadAfterBookAction() {
  loadRecentBooks();
  loadFinishedBooks();
  loadStats();
  if (recentBooks.empty()) {
    selectorIndex = 0;
  } else if (selectorIndex >= recentBooks.size()) {
    selectorIndex = recentBooks.size() - 1;
  }
  requestUpdate(true);
}

void RecentBooksActivity::promptDeleteBook(const RecentBook& book) {
  const std::string path = book.path;
  auto handler = [this, path](const ActivityResult& res) {
    if (res.isCancelled) {
      LOG_DBG("RBA", "Delete cancelled");
      return;
    }

    LOG_DBG("RBA", "Attempting to delete: %s", path.c_str());
    BookActions::clearFileMetadata(path);
    if (!Storage.remove(path.c_str())) {
      LOG_ERR("RBA", "Failed to delete file: %s", path.c_str());
      return;
    }

    RECENT_BOOKS.removeByPath(path);
    reloadAfterBookAction();
  };

  const std::string heading = tr(STR_DELETE) + std::string("? ");
  startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, heading, book.title),
                         std::move(handler));
}

void RecentBooksActivity::promptRemoveBook(const std::string& path, const std::string& title) {
  auto handler = [this, path](const ActivityResult& res) {
    if (res.isCancelled) {
      LOG_DBG("RBA", "Remove from recents cancelled");
      return;
    }
    if (RECENT_BOOKS.removeByPath(path)) {
      LOG_DBG("RBA", "Removed from recents: %s", path.c_str());
      reloadAfterBookAction();
    }
  };

  startActivityForResult(
      std::make_unique<ConfirmationActivity>(renderer, mappedInput, tr(STR_REMOVE_FROM_RECENTS), title,
                                             /*ignoreInitialConfirmRelease=*/false),
      std::move(handler));
}

void RecentBooksActivity::showBookActionMenu(const size_t bookIndex, const bool ignoreInitialConfirmRelease) {
  if (bookIndex >= recentBooks.size()) return;

  const RecentBook book = recentBooks[bookIndex];
  std::vector<FileBrowserActionActivity::MenuItem> items =
      BookActions::buildBookActionItems(book.path, /*includeRemoveFromRecents=*/true);

  startActivityForResult(
      std::make_unique<FileBrowserActionActivity>(renderer, mappedInput, book.title, std::move(items),
                                                  ignoreInitialConfirmRelease),
      [this, book](const ActivityResult& result) {
        if (result.isCancelled) {
          return;
        }

        const auto* actionResult = std::get_if<FileBrowserActionResult>(&result.data);
        if (!actionResult) {
          LOG_ERR("RBA", "Book action result missing");
          return;
        }

        switch (static_cast<FileBrowserAction>(actionResult->action)) {
          case FileBrowserAction::Delete:
            promptDeleteBook(book);
            return;
          case FileBrowserAction::DeleteCache:
            startActivityForResult(
                std::make_unique<ConfirmationActivity>(
                    renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_DELETE_CACHE), book.title),
                [this, book](const ActivityResult& confirmation) {
                  if (!confirmation.isCancelled) {
                    if (!BookActions::clearBookCache(book.path)) {
                      LOG_ERR("RBA", "Failed to clear book cache for: %s", book.path.c_str());
                    } else {
                      BookActions::drawToast(renderer, tr(STR_BOOK_CACHE_DELETED));
                      delay(1000);
                    }
                  }
                  reloadAfterBookAction();
                });
            return;
          case FileBrowserAction::DeleteStats:
            startActivityForResult(
                std::make_unique<ConfirmationActivity>(
                    renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_DELETE_BOOK_STATS), book.title),
                [this, book](const ActivityResult& confirmation) {
                  if (!confirmation.isCancelled) {
                    if (!BookActions::deleteBookStats(book.path)) {
                      LOG_ERR("RBA", "Failed to delete book stats for: %s", book.path.c_str());
                    } else {
                      BookActions::drawToast(renderer, tr(STR_BOOK_STATS_DELETED));
                      delay(1000);
                    }
                  }
                  reloadAfterBookAction();
                });
            return;
          case FileBrowserAction::ResetReaderSettings:
            startActivityForResult(
                std::make_unique<ConfirmationActivity>(
                    renderer, mappedInput, BookActions::confirmationHeading(StrId::STR_RESET_BOOK_READER_SETTINGS),
                    book.title),
                [this, book](const ActivityResult& confirmation) {
                  if (!confirmation.isCancelled) {
                    if (!BookActions::resetBookReaderSettings(book.path)) {
                      LOG_ERR("RBA", "Failed to reset reader settings for: %s", book.path.c_str());
                    } else {
                      BookActions::drawToast(renderer, tr(STR_BOOK_READER_SETTINGS_RESET));
                      delay(1000);
                    }
                  }
                  reloadAfterBookAction();
                });
            return;
          case FileBrowserAction::ToggleCompleted: {
            bool completed = false;
            if (BookActions::toggleBookCompleted(book.path, book.title, completed)) {
              BookActions::drawToast(renderer, completed ? tr(STR_MARKED_FINISHED) : tr(STR_MARKED_UNFINISHED));
              delay(1000);
            }
            reloadAfterBookAction();
            return;
          }
          case FileBrowserAction::EpubRenderMode: {
            const uint8_t currentIndex =
                BookActions::epubRenderModeDisplayIndex(EpubReaderActivity::loadBookRenderMode(book.path));
            startActivityForResult(
                std::make_unique<OptionSelectionActivity>(renderer, mappedInput, "RecentEpubRenderModeSelect",
                                                          StrId::STR_EPUB_RENDER_MODE,
                                                          BookActions::epubRenderModeOptions(), currentIndex),
                [this, book](const ActivityResult& selectionResult) {
                  if (!selectionResult.isCancelled) {
                    const auto* selection = std::get_if<OptionSelectionResult>(&selectionResult.data);
                    if (selection != nullptr &&
                        !EpubReaderActivity::saveBookRenderMode(
                            book.path, BookActions::epubRenderModeForDisplayIndex(selection->index))) {
                      LOG_ERR("RBA", "Failed to save render mode for: %s", book.path.c_str());
                    }
                  }
                  reloadAfterBookAction();
                });
            return;
          }
          case FileBrowserAction::RemoveFromRecents:
            promptRemoveBook(book.path, book.title);
            return;
          case FileBrowserAction::PinFavorite:
          case FileBrowserAction::UnpinFavorite:
          case FileBrowserAction::SetSleepFolder:
          case FileBrowserAction::ClearSleepFolder:
          case FileBrowserAction::ViewBookmarks:
          case FileBrowserAction::ViewClippings:
          case FileBrowserAction::DeleteBookmarks:
          case FileBrowserAction::DeleteClippings:
            return;
        }
      });
}

void RecentBooksActivity::render(RenderLock&&) {
  // Prewarm the metadata glyphs (titles/authors may be Arabic or CJK) for the visible tab.
  std::vector<const char*> metadataText;
  if (currentTab == Tab::Recent) {
    metadataText.reserve(recentBooks.size() * 2);
    for (size_t i = 0; i < recentBooks.size(); ++i) {
      metadataText.push_back(recentBooks[i].title.c_str());
      metadataText.push_back(recentSubtitles[i].c_str());
    }
  } else if (currentTab == Tab::Finished) {
    metadataText.reserve(finishedBooks.size() * 2);
    for (size_t i = 0; i < finishedBooks.size(); ++i) {
      metadataText.push_back(finishedBooks[i].title.c_str());
      metadataText.push_back(finishedSubtitles[i].c_str());
    }
  }
  if (!metadataText.empty()) renderer.prewarmUiMetadata(metadataText.data(), metadataText.size());

  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();

  CompactHeader::drawTitle(renderer, tr(STR_MENU_LIBRARY));

  const int tabBarTop = CompactHeader::headerBottomY(metrics);
  const std::vector<TabInfo> tabs = {
      {tr(STR_RECENTS), currentTab == Tab::Recent},
      {tr(STR_STATS_COMPLETED_LBL), currentTab == Tab::Finished},
      {tr(STR_STATS_SHORT), currentTab == Tab::Stats},
  };
  GUI.drawTabBar(renderer, Rect{0, tabBarTop, pageWidth, metrics.tabBarHeight}, tabs, true);

  const int contentTop = tabBarTop + metrics.tabBarHeight + metrics.verticalSpacing;
  const int contentHeight = pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const Rect listRect{0, contentTop, pageWidth, contentHeight};

  switch (currentTab) {
    case Tab::Recent:
      if (recentBooks.empty()) {
        renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, contentTop + 20, tr(STR_NO_RECENT_BOOKS));
      } else {
        GUI.drawList(
            renderer, listRect, recentBooks.size(), selectorIndex, [this](int i) { return recentBooks[i].title; },
            [this](int i) { return recentSubtitles[i]; },
            [this](int i) { return UITheme::getFileIcon(recentBooks[i].path); });
      }
      break;
    case Tab::Finished:
      if (finishedBooks.empty()) {
        renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, contentTop + 20, tr(STR_NO_FINISHED_BOOKS));
      } else {
        GUI.drawList(
            renderer, listRect, finishedBooks.size(), selectorIndex, [this](int i) { return finishedBooks[i].title; },
            [this](int i) { return finishedSubtitles[i]; }, [](int) { return UIIcon::Book; });
      }
      break;
    case Tab::Stats:
      GUI.drawList(
          renderer, listRect, statRows.size(), selectorIndex, [this](int i) { return statRows[i].first; }, nullptr,
          nullptr, [this](int i) { return statRows[i].second; });
      break;
    case Tab::Count:
      break;
  }

  // Help text
  const auto labels = mappedInput.mapLabels(tr(STR_HOME), tr(STR_OPEN), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
