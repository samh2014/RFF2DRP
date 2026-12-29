//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "SettingsPanel.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include <numbers>
#include <ranges>
#include <utility>

#include "../../constants/Constants.hpp"
#include "../RFF2.hpp"
#include "BottomPanel.hpp"
#include "FnExplore.hpp"
#include "FnFile.hpp"
#include "FnFractal.hpp"
#include "FnRender.hpp"
#include "FnShader.hpp"
#include "FnVideo.hpp"
#include "misc/cpp/imgui_stdlib.h"

namespace merutilm::rff2 {
    namespace {
        const Settings &getDefaults() {
            static const Settings defaults = RFF2::genDefaultSettings();
            return defaults;
        }

        size_t getSize(const ImGuiDataType type) {
            switch (type) {
                case ImGuiDataType_S8:
                case ImGuiDataType_U8:
                    return 1;
                case ImGuiDataType_S16:
                case ImGuiDataType_U16:
                    return 2;
                case ImGuiDataType_S32:
                case ImGuiDataType_U32:
                case ImGuiDataType_Float:
                    return 4;
                default:
                    return 8;
            }
        }

        bool isInside(const void *value, const void *begin, const size_t size) {
            const auto *p = static_cast<const char *>(value);
            const auto *b = static_cast<const char *>(begin);
            return std::greater_equal<>()(p, b) && std::less<>()(p, b + size);
        }
    } // namespace

    // ---------------------------------------------------------------------------------------------------------- frame

    void SettingsPanel::render(RFF2 &app) {
        animations.update(ImGui::GetIO().DeltaTime);
        wheelScroll = std::exchange(hoveredScroll, {});
        settingsBegin = reinterpret_cast<const char *>(&app.getSettings());
        if (const uint64_t count = app.getRequests().recomputeRequestCount; count != recomputeCount) {
            recomputeCount = count;
            recomputeRequired = false;
        }

        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_F, ImGuiInputFlags_RouteGlobal)) {
            setVisible(true);
            setPageVisible(true);
            searchFocusRequested = true;
        }
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_B, ImGuiInputFlags_RouteGlobal))
            toggle();
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal))
            app.undoExploration();
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, ImGuiInputFlags_RouteGlobal))
            app.redoExploration();

        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const float maxHeight = display.y - BottomPanel::getHeight();
        const float maxWidth = std::max(display.x - Constants::UI::RAIL_WIDTH, Constants::UI::MIN_PAGE_WIDTH);
        const float currentPageWidth = std::min(pageWidth, maxWidth);
        const float width = Constants::UI::RAIL_WIDTH + currentPageWidth * pageVisibility;

        if (visibility <= 0)
            return;

        // the floating panel must be inside of the window even if the window becomes smaller
        floatingHeight = std::max(floatingHeight, Constants::UI::MIN_FLOATING_HEIGHT);
        const float height = std::lerp(maxHeight, std::min(floatingHeight, maxHeight), floatingRatio);
        floatingOffset.x = std::clamp(floatingOffset.x, 0.0f, std::max(display.x - width, 0.0f));
        floatingOffset.y = std::clamp(floatingOffset.y, 0.0f, std::max(maxHeight - floatingHeight, 0.0f));

        // the docked panel keeps its size and moves to the outside of the window, the floating one fades in its place
        const float distance =
                (width + floatingOffset.x * floatingRatio) * std::lerp(visibility, 1.0f, floatingRatio);
        const float opacity = std::lerp(1.0f, visibility, floatingRatio);
        ImGui::SetNextWindowPos(ImVec2(display.x - distance, floatingOffset.y * floatingRatio));
        ImGui::SetNextWindowSize(ImVec2(width, height));
        ImGui::SetNextWindowBgAlpha(std::lerp(1.0f, Constants::UI::FLOATING_OPACITY, floatingRatio) * opacity);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, opacity);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Constants::UI::FLOATING_ROUNDING * floatingRatio);
        ImGui::Begin("##SettingsPanel", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                             ImGuiWindowFlags_NoSavedSettings);
        ImGui::PopStyleVar(2);

        const float contentHeight = height - Constants::UI::SPLITTER_WIDTH * floatingRatio;
        if (pageVisibility > 0)
            renderPage(app, currentPageWidth, contentHeight);
        renderRail(height);
        if (floating)
            renderHeightSplitter(width, contentHeight, maxHeight);
        updateDrag();
        ImGui::End();
        ImGui::PopStyleVar();
    }

    void SettingsPanel::setVisible(const bool value) {
        if (visible == value)
            return;
        visible = value;
        if (visible)
            animations.animateTo(visibility, 1, Ease::OUT_CUBIC, Constants::UI::SLIDE_SECONDS);
        else
            animations.animateTo(visibility, 0, Ease::IN_CUBIC, Constants::UI::SLIDE_SECONDS);
    }

    void SettingsPanel::setPageVisible(const bool value) {
        if (pageVisible == value)
            return;
        pageVisible = value;
        animations.animateTo(pageVisibility, pageVisible ? 1.0f : 0.0f, Ease::IN_OUT_CUBIC,
                             Constants::UI::SLIDE_SECONDS);
    }

    void SettingsPanel::setPage(const Page target) {
        if (page == target)
            return;
        page = target;
        animations.animateTo(railPosition, static_cast<float>(page), Ease::OUT_BACK, Constants::UI::SLIDE_SECONDS);
        animations.animate(&pageAppearance, [this](const float t) { pageAppearance = t; }, Ease::OUT_CUBIC);
        pageAppearance = 0;
    }

    void SettingsPanel::setFloating(const bool value) {
        if (floating == value)
            return;
        floating = value;
        animations.animateTo(floatingRatio, floating ? 1.0f : 0.0f, Ease::IN_OUT_CUBIC, Constants::UI::SLIDE_SECONDS);
    }

    void SettingsPanel::setCardOpened(CardState &card, const bool value) {
        if (card.opened == value)
            return;
        card.opened = value;
        animations.animateTo(card.openness, card.opened ? 1.0f : 0.0f, Ease::OUT_CUBIC);
    }

    void SettingsPanel::updateDrag() {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered() &&
            ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows)) {
            pressedOffset = floating ? floatingOffset : ImVec2(0, 0);
            dragged = false;
        }
        if (!pressedOffset)
            return;

        // the click does not detach the panel
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            const ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
            floatingOffset = {pressedOffset->x - delta.x, pressedOffset->y + delta.y};
            dragged = true;
            setFloating(true);
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }

        const bool dockable = dragged && floatingOffset.x < Constants::UI::DOCK_DISTANCE;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            pressedOffset = std::nullopt;
            if (dockable)
                setFloating(false);
        } else if (dockable) {
            // the guideline is displayed only if the panel will be docked
            const ImVec2 display = ImGui::GetIO().DisplaySize;
            ImGui::GetForegroundDrawList()->AddRectFilled({display.x - Constants::UI::DOCK_GUIDE_WIDTH, 0},
                                                          {display.x, display.y - BottomPanel::getHeight()},
                                                          Constants::UI::ACCENT_COLOR);
        }
    }

    ImVec4 SettingsPanel::getBackgroundColor(const ImU32 color) const {
        ImVec4 result = ImGui::ColorConvertU32ToFloat4(color);
        result.w *= std::lerp(1.0f, Constants::UI::FLOATING_OPACITY, floatingRatio);
        return result;
    }

    void SettingsPanel::renderRail(const float height) {
        ImDrawList *draw = ImGui::GetWindowDrawList();
        const ImVec2 origin = {ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - Constants::UI::RAIL_WIDTH,
                               ImGui::GetWindowPos().y};
        draw->AddRectFilled(origin, {origin.x + Constants::UI::RAIL_WIDTH, origin.y + height},
                            ImGui::GetColorU32(getBackgroundColor(Constants::UI::RAIL_COLOR)),
                            Constants::UI::FLOATING_ROUNDING * floatingRatio, ImDrawFlags_RoundCornersRight);

        // all pages must be visible in the small window
        const float itemHeight = std::min(Constants::UI::RAIL_ITEM_HEIGHT, height / static_cast<float>(PAGES.size()));
        if (pageVisible && !isSearching()) {
            const float y = origin.y + railPosition * itemHeight;
            draw->AddRectFilled({origin.x + 5, y + 3}, {origin.x + Constants::UI::RAIL_WIDTH - 5, y + itemHeight - 3},
                                ImGui::GetColorU32(Constants::UI::ACCENT_WEAK_COLOR), 8);
            draw->AddRectFilled({origin.x + Constants::UI::RAIL_WIDTH - 3, y + 12},
                                {origin.x + Constants::UI::RAIL_WIDTH, y + itemHeight - 12},
                                ImGui::GetColorU32(Constants::UI::ACCENT_COLOR), 2);
        }

        for (size_t i = 0; i < PAGES.size(); ++i) {
            const bool selected = pageVisible && !isSearching() && page == static_cast<Page>(i);
            const ImVec2 min = {origin.x, origin.y + static_cast<float>(i) * itemHeight};
            ImGui::SetCursorScreenPos(min);
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::InvisibleButton("##page", {Constants::UI::RAIL_WIDTH, itemHeight})) {
                setPageVisible(!selected);
                setPage(static_cast<Page>(i));
                search.clear();
            }
            ImGui::PopID();

            const bool hovered = ImGui::IsItemHovered();
            const ImU32 color = ImGui::GetColorU32(selected || hovered ? ImGuiCol_Text : ImGuiCol_TextDisabled);
            if (hovered && !selected) {
                draw->AddRectFilled({min.x + 5, min.y + 3},
                                    {min.x + Constants::UI::RAIL_WIDTH - 5, min.y + itemHeight - 3},
                                    ImGui::GetColorU32(Constants::UI::HOVERED_COLOR), 8);
            }
            if (hovered)
                ImGui::SetTooltip("%s", PAGES[i].description);

            drawIcon(draw, static_cast<Page>(i), {min.x + Constants::UI::RAIL_WIDTH / 2, min.y + itemHeight / 2 - 9},
                     11, selected ? ImGui::GetColorU32(Constants::UI::ACCENT_COLOR) : color);
            ImGui::PushFont(nullptr, Constants::UI::SMALL_FONT_SIZE);
            const float textWidth = ImGui::CalcTextSize(PAGES[i].name).x;
            draw->AddText({min.x + (Constants::UI::RAIL_WIDTH - textWidth) / 2, min.y + itemHeight / 2 + 5}, color,
                          PAGES[i].name);
            ImGui::PopFont();
        }
    }

    void SettingsPanel::drawIcon(ImDrawList *draw, const Page target, const ImVec2 center, const float radius,
                                 const ImU32 color) {
        constexpr float THICKNESS = 1.8f;
        const auto at = [&](const float x, const float y) {
            return ImVec2(center.x + x * radius, center.y + y * radius);
        };
        switch (target) {
            using enum Page;
            case FILE:
                draw->AddLine(at(-0.9f, -0.6f), at(-0.2f, -0.6f), color, THICKNESS);
                draw->AddLine(at(-0.2f, -0.6f), at(0, -0.3f), color, THICKNESS);
                draw->AddRect(at(-0.9f, -0.3f), at(0.9f, 0.75f), color, 2, 0, THICKNESS);
                draw->AddLine(at(-0.9f, -0.6f), at(-0.9f, -0.2f), color, THICKNESS);
                break;
            case LOCATION:
                draw->AddCircle(center, radius * 0.6f, color, 0, THICKNESS);
                draw->AddLine(at(-1, 0), at(-0.3f, 0), color, THICKNESS);
                draw->AddLine(at(0.3f, 0), at(1, 0), color, THICKNESS);
                draw->AddLine(at(0, -1), at(0, -0.3f), color, THICKNESS);
                draw->AddLine(at(0, 0.3f), at(0, 1), color, THICKNESS);
                break;
            case FRACTAL:
                draw->AddCircle(at(0.25f, 0), radius * 0.65f, color, 0, THICKNESS);
                draw->AddCircle(at(-0.7f, 0), radius * 0.3f, color, 0, THICKNESS);
                draw->AddCircleFilled(at(0.25f, -0.85f), radius * 0.15f, color);
                draw->AddCircleFilled(at(0.25f, 0.85f), radius * 0.15f, color);
                break;
            case DISPLAY:
                draw->AddRect(at(-1, -0.75f), at(1, 0.45f), color, 2, 0, THICKNESS);
                draw->AddLine(at(0, 0.45f), at(0, 0.8f), color, THICKNESS);
                draw->AddLine(at(-0.5f, 0.85f), at(0.5f, 0.85f), color, THICKNESS);
                break;
            case PATTERN:
                for (int i = 0; i < 4; ++i) {
                    const float x = -0.85f + 0.5f * static_cast<float>(i);
                    draw->AddRectFilled(at(x, -0.75f), at(x + 0.28f, 0.75f), color, 2);
                }
                break;
            case SURFACE:
                draw->AddTriangle(at(-1, 0.7f), at(-0.25f, -0.7f), at(0.5f, 0.7f), color, THICKNESS);
                draw->AddLine(at(0.2f, 0.1f), at(0.5f, -0.3f), color, THICKNESS);
                draw->AddLine(at(0.5f, -0.3f), at(1, 0.7f), color, THICKNESS);
                draw->AddLine(at(0.5f, 0.7f), at(1, 0.7f), color, THICKNESS);
                break;
            case LIGHT:
                draw->AddCircleFilled(center, radius * 0.4f, color);
                for (int i = 0; i < 8; ++i) {
                    const float angle = static_cast<float>(i) * std::numbers::pi_v<float> / 4;
                    draw->AddLine(at(std::cos(angle) * 0.65f, std::sin(angle) * 0.65f),
                                  at(std::cos(angle), std::sin(angle)), color, THICKNESS);
                }
                break;
            case COLOR:
                draw->AddCircle(at(0, -0.35f), radius * 0.55f, color, 0, THICKNESS);
                draw->AddCircle(at(-0.4f, 0.35f), radius * 0.55f, color, 0, THICKNESS);
                draw->AddCircle(at(0.4f, 0.35f), radius * 0.55f, color, 0, THICKNESS);
                break;
            case VIDEO:
                draw->AddRect(at(-1, -0.7f), at(1, 0.7f), color, 3, 0, THICKNESS);
                draw->AddTriangleFilled(at(-0.3f, -0.4f), at(-0.3f, 0.4f), at(0.45f, 0), color);
                break;
            default:
                break;
        }
    }

    void SettingsPanel::renderPage(RFF2 &app, const float width, const float height) {
        const ImVec2 origin = ImGui::GetWindowPos();

        // the page keeps its width and is cut at the rail while it is moving
        ImGui::SetCursorScreenPos(origin);
        ImGui::BeginChild("##PageClip", {std::max(width * pageVisibility, 1.0f), height}, 0,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        ImGui::InvisibleButton("##splitter", {Constants::UI::SPLITTER_WIDTH, height});
        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                                      ImGui::GetColorU32(Constants::UI::ACCENT_WEAK_COLOR));
        }
        if (ImGui::IsItemActive())
            pageWidth = std::clamp(origin.x + width - ImGui::GetIO().MousePos.x, Constants::UI::MIN_PAGE_WIDTH,
                                   Constants::UI::MAX_PAGE_WIDTH);

        ImGui::SetCursorScreenPos({origin.x + Constants::UI::SPLITTER_WIDTH, origin.y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 12));
        ImGui::BeginChild("##Page", {width - Constants::UI::SPLITTER_WIDTH, height},
                          ImGuiChildFlags_AlwaysUseWindowPadding,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        renderHeader();

        const float actionHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y * 2;
        // the scroll position of each page is kept
        beginScroll(isSearching() ? "##Search" : PAGES[static_cast<size_t>(page)].name,
                    {0, ImGui::GetContentRegionAvail().y - actionHeight});

        // the items of 0 are skipped
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * std::max(pageAppearance, 0.01f));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + Constants::UI::PAGE_APPEARANCE_OFFSET * (1 - pageAppearance));
        foundRows = 0;
        if (isSearching()) {
            for (size_t i = 0; i < PAGES.size(); ++i) {
                renderCards(app, static_cast<Page>(i));
            }
            if (foundRows == 0)
                ImGui::TextDisabled("No settings found.");
        } else {
            renderCards(app, page);
        }
        ImGui::PopStyleVar();
        ImGui::EndChild();

        renderActions(app);
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
    }

    void SettingsPanel::renderHeightSplitter(const float width, const float height, const float maxHeight) {
        const ImVec2 origin = ImGui::GetWindowPos();
        ImGui::SetCursorScreenPos({origin.x, origin.y + height});
        ImGui::InvisibleButton("##heightSplitter", {width, Constants::UI::SPLITTER_WIDTH});

        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
            ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                                      ImGui::GetColorU32(Constants::UI::ACCENT_WEAK_COLOR));
        }
        if (ImGui::IsItemActive())
            floatingHeight = std::clamp(ImGui::GetIO().MousePos.y - origin.y, Constants::UI::MIN_FLOATING_HEIGHT,
                                        std::max(maxHeight - origin.y, Constants::UI::MIN_FLOATING_HEIGHT));
    }

    void SettingsPanel::renderHeader() {
        const PageInfo &info = PAGES[static_cast<size_t>(page)];
        const ImVec2 begin = ImGui::GetCursorPos();
        const float width = ImGui::GetContentRegionAvail().x;
        ImGui::PushFont(nullptr, Constants::UI::TITLE_FONT_SIZE);
        ImGui::TextUnformatted(isSearching() ? "Search" : info.name);
        ImGui::PopFont();
        ImGui::PushFont(nullptr, Constants::UI::SMALL_FONT_SIZE);
        ImGui::TextDisabled("%s", isSearching() ? "The settings of all pages" : info.description);
        ImGui::PopFont();

        const ImVec2 end = ImGui::GetCursorPos();
        if (!isSearching())
            renderFoldButton(begin, width);
        ImGui::SetCursorPos(end);

        const float clearWidth = isSearching() ? ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x : 0;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - clearWidth);
        if (searchFocusRequested) {
            ImGui::SetKeyboardFocusHere();
            searchFocusRequested = false;
        }
        ImGui::InputTextWithHint("##search", "Search settings (Ctrl+F)", &search);
        if (clearWidth > 0) {
            ImGui::SameLine();
            if (ImGui::Button("X", {ImGui::GetFrameHeight(), 0}))
                search.clear();
        }
        ImGui::Spacing();
    }

    void SettingsPanel::renderFoldButton(const ImVec2 position, const float width) {
        const bool foldable = std::ranges::any_of(cards, [this](const auto &card) {
            return card.second.page == page && card.second.opened;
        });
        const char *label = foldable ? "Fold All" : "Unfold All";
        const float buttonWidth = ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2;

        ImGui::SetCursorPos({position.x + width - buttonWidth, position.y});
        if (ImGui::Button(label)) {
            for (auto &card: cards | std::views::values) {
                if (card.page == page)
                    setCardOpened(card, !foldable);
            }
        }
    }

    void SettingsPanel::renderActions(RFF2 &app) {
        ImGui::Separator();
        const ComputeState state = app.getRequests().recomputeRequestedState;
        const float resetWidth = ImGui::CalcTextSize("Reset All").x + ImGui::GetStyle().FramePadding.x * 2;
        const float width = ImGui::GetContentRegionAvail().x - resetWidth - ImGui::GetStyle().ItemSpacing.x;

        // the size and the position are the same while it is running, so it is easy to cancel
        if (state == ComputeState::REQUESTED || state == ComputeState::RUNNING)
            FnExplore::cancelRender(app, width);
        else
            FnExplore::recompute(app, width, recomputeRequired);

        ImGui::SameLine();
        FnExplore::reset(app);
    }

    void SettingsPanel::renderCards(RFF2 &app, const Page target) {
        switch (target) {
            using enum Page;
            case FILE:
                FnFile::files(app, *this);
                break;
            case LOCATION:
                FnFractal::location(app, *this);
                FnExplore::minibrot(app, *this);
                break;
            case FRACTAL:
                FnFractal::iterations(app, *this);
                FnFractal::reference(app, *this);
                FnFractal::mpa(app, *this);
                FnFractal::hnre(app, *this);
                break;
            case DISPLAY:
                FnRender::setResolutionProperties(app, *this);
                FnRender::setRenderProperties(app, *this);
                FnRender::setComputeShader(app, *this);
                break;
            case PATTERN:
                FnShader::palette(app, *this);
                FnShader::stripe(app, *this);
                break;
            case SURFACE:
                FnShader::surface(app, *this);
                FnShader::edgeGlow(app, *this);
#ifdef USE_EXPERIMENTAL_3D
                FnShader::fractal3D(app, *this);
#endif
                break;
            case LIGHT:
                FnShader::fog(app, *this);
                FnShader::bloom(app, *this);
                FnShader::lightRays(app, *this);
                break;
            case COLOR:
                FnShader::color(app, *this);
                FnShader::toneMapping(app, *this);
                FnShader::noiseReduction(app, *this);
                break;
            case VIDEO:
                FnVideo::dataSettings(app, *this);
                FnVideo::animationSettings(app, *this);
                FnVideo::exportSettings(app, *this);
                break;
            default:
                break;
        }
    }

    void SettingsPanel::beginScroll(const char *id, const ImVec2 &size) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::BeginChild(id, size, 0, ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();

        ScrollState &scroll = scrolls[id];
        // the cards are the child windows
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
            hoveredScroll = id;

        const auto &io = ImGui::GetIO();
        if (wheelScroll == id && io.MouseWheel != 0 && !io.KeyCtrl) {
            const float begin = ImGui::GetScrollY();
            if (!animations.isRunning(&scroll))
                scroll.target = begin;
            scroll.position = begin;
            scroll.target = std::clamp(scroll.target - Constants::UI::SMOOTH_SCROLL_SENSITIVITY * io.MouseWheel, 0.0f,
                                       ImGui::GetScrollMaxY());
            animations.animate(
                    &scroll, [&scroll, begin](const float t) { scroll.position = std::lerp(begin, scroll.target, t); },
                    Ease::OUT_CUBIC);
        }

        // the scroll bar has priority
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            animations.stop(&scroll);
        if (animations.isRunning(&scroll))
            ImGui::SetScrollY(scroll.position);
    }

    // ----------------------------------------------------------------------------------------------------------- card

    bool SettingsPanel::matches(const char *label) const {
        const auto contains = [this](const std::string_view target) {
            return !std::ranges::search(target, search, [](const char a, const char b) {
                        return std::tolower(static_cast<unsigned char>(a)) ==
                               std::tolower(static_cast<unsigned char>(b));
                    }).empty();
        };
        return !isSearching() || contains(label) || (currentCard != nullptr && contains(currentCard));
    }

    void SettingsPanel::beginCard(const char *title, const std::function<void()> &header) {
        ImGui::PushID(title);
        ++cardDepth;
        if (cardDepth > 1) {
            if (!isSearching())
                ImGui::SeparatorText(title);
            return;
        }

        currentCard = title;
        cardOpened = false;
        if (isSearching())
            return;

        CardState &card = cards[title];
        card.page = page;

        ImGuiChildFlags flags = ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;

        // the height must be updated even if it is outside of the scroll
        if (animations.isRunning(&card.openness))
            flags |= ImGuiChildFlags_AlwaysAutoResize;

        ImGui::PushStyleColor(ImGuiCol_ChildBg, getBackgroundColor(Constants::UI::CARD_COLOR));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10);
        ImGui::BeginChild("##card", {0, 0}, flags, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        cardOpened = true;

        const ImVec2 begin = ImGui::GetCursorPos();
        if (header)
            header();

        ImGui::SetCursorPos(begin);
        renderCardTitle(title, card);

        // the rows are drawn in the child window, which becomes shorter while the card is folded
        const float gap = ImGui::GetStyle().ItemSpacing.y * 2;
        ImGui::SetCursorPosY(begin.y + ImGui::GetFrameHeight() + gap * card.openness);
        const bool folded = card.openness <= 0;
        const bool opened = card.openness >= 1;

        // skips all rows if the area is empty. It belongs to the card, so it must be restored after the rows are ended
        ImGui::PushClipRect({0, 0}, folded ? ImVec2(0, 0) : ImGui::GetIO().DisplaySize, true);

        // the minimum height depends on it
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        rowsVisible = ImGui::BeginChild(
                "##rows", {0, opened ? 0 : std::max(card.height * card.openness, 1.0f)},
                opened ? ImGuiChildFlags_AutoResizeY : ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
    }

    void SettingsPanel::renderCardTitle(const char *title, CardState &card) {
        const float height = ImGui::GetFrameHeight();

        // the switch and the presets are drawn first, so they have priority
        if (ImGui::InvisibleButton("##title", {ImGui::GetContentRegionAvail().x, height}))
            setCardOpened(card, !card.opened);

        const ImVec2 min = ImGui::GetItemRectMin();
        ImDrawList *draw = ImGui::GetWindowDrawList();

        // it points to the right if the card is folded, and to the bottom if it is opened
        constexpr float RADIUS = 4;
        const float angle = card.openness * std::numbers::pi_v<float> / 2;
        const ImVec2 center = {min.x + RADIUS + 1, min.y + height / 2};
        const auto at = [&](const float x, const float y) {
            return ImVec2(center.x + (x * std::cos(angle) - y * std::sin(angle)) * RADIUS,
                          center.y + (x * std::sin(angle) + y * std::cos(angle)) * RADIUS);
        };
        const ImU32 color = ImGui::GetColorU32(ImGui::IsItemHovered() ? ImGuiCol_Text : ImGuiCol_TextDisabled);
        draw->AddLine(at(-0.5f, -1), at(0.5f, 0), color, 1.8f);
        draw->AddLine(at(0.5f, 0), at(-0.5f, 1), color, 1.8f);

        const float x = min.x + Constants::UI::CARD_ARROW_WIDTH;
        draw->AddText({x, min.y + (height - ImGui::GetTextLineHeight()) / 2}, ImGui::GetColorU32(ImGuiCol_Text), title);

        // the points of the rows are not visible in the folded card
        if (card.changed && !card.opened)
            draw->AddCircleFilled({x + ImGui::CalcTextSize(title).x + 12, center.y}, 3,
                                  ImGui::GetColorU32(Constants::UI::CHANGED_MARK_COLOR));
        card.changed = false;
    }

    void SettingsPanel::endCard() {
        --cardDepth;
        if (cardDepth == 0) {
            if (cardOpened && !isSearching()) {
                // the size of the rows is unknown while they are skipped
                if (rowsVisible)
                    cards[currentCard].height = ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y;
                ImGui::EndChild();
                ImGui::PopClipRect();
                ImGui::EndChild();
            }
            cardOpened = false;
            currentCard = nullptr;
        }
        ImGui::PopID();
    }

    void SettingsPanel::openCardWindow(const char *title) {
        ++foundRows;
        if (cardOpened || !isSearching())
            return;
        ImGui::SeparatorText(title);
        cardOpened = true;
    }

    bool SettingsPanel::toggleSwitch(const char *id, const bool value) {
        const float height = ImGui::GetFrameHeight();
        const float width = height * Constants::UI::SWITCH_WIDTH_RATIO;
        const bool clicked = ImGui::InvisibleButton(id, {width, height});
        const ImVec2 min = ImGui::GetItemRectMin();
        const float radius = height * 0.34f;
        const float y = min.y + height / 2;

        SwitchState &state = switches.try_emplace(ImGui::GetItemID(), value, value ? 1.0f : 0.0f).first->second;
        if (state.value != value)
            animations.animateTo(state.position, value ? 1.0f : 0.0f, Ease::OUT_CUBIC);
        state.value = value;

        const ImVec4 off = ImGui::ColorConvertU32ToFloat4(Constants::UI::SWITCH_OFF_COLOR);
        const ImVec4 on = ImGui::ColorConvertU32ToFloat4(Constants::UI::ACCENT_COLOR);
        const ImVec4 mixed = {std::lerp(off.x, on.x, state.position), std::lerp(off.y, on.y, state.position),
                              std::lerp(off.z, on.z, state.position), 1};
        const ImU32 color = ImGui::GetColorU32(mixed); // the alpha of the disabled items
        ImDrawList *draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled({min.x + 2, y - radius}, {min.x + width - 2, y + radius}, color, radius);
        draw->AddCircleFilled({std::lerp(min.x + 2 + radius, min.x + width - 2 - radius, state.position), y},
                              radius - 2.5f, ImGui::GetColorU32(ImGuiCol_Text));
        return clicked;
    }

    void SettingsPanel::clearEditedValues(const void *settings, const size_t size) {
        std::erase_if(editedValues, [&](const auto &edited) { return isInside(edited.first, settings, size); });
    }

    void SettingsPanel::restoreEditedValues(void *settings, const void *source, const size_t size) const {
        for (const auto &[value, valueSize]: editedValues) {
            if (isInside(value, settings, size)) {
                const auto offset = static_cast<const char *>(value) - static_cast<const char *>(settings);
                std::memcpy(static_cast<char *>(settings) + offset, static_cast<const char *>(source) + offset,
                            valueSize);
            }
        }
    }

    // ------------------------------------------------------------------------------------------------------------ row

    bool SettingsPanel::beginRow(const char *label, void *value, const size_t size, bool &changed) {
        helpAvailable = matches(label);
        labelHovered = false;
        if (!helpAvailable)
            return false;
        openCardWindow(currentCard);
        ImGui::PushID(label);

        const float height = ImGui::GetFrameHeight();
        const float width = ImGui::GetContentRegionAvail().x;
        // the default value is at the same position of the default settings
        const char *defaultValue = nullptr;
        if (value != nullptr && isInside(value, settingsBegin, sizeof(Settings)))
            defaultValue =
                    reinterpret_cast<const char *>(&getDefaults()) + (static_cast<char *>(value) - settingsBegin);

        if (defaultValue != nullptr && std::memcmp(value, defaultValue, size) != 0) {
            if (!isSearching())
                cards[currentCard].changed = true;
            if (ImGui::InvisibleButton("##reset", {Constants::UI::CHANGED_MARK_WIDTH, height})) {
                std::memcpy(value, defaultValue, size);
                changed = true;
            }
            const ImVec2 min = ImGui::GetItemRectMin();
            ImGui::GetWindowDrawList()->AddCircleFilled({min.x + 5, min.y + height / 2},
                                                        ImGui::IsItemHovered() ? 5.0f : 3.0f,
                                                        ImGui::GetColorU32(Constants::UI::CHANGED_MARK_COLOR));
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Changed. Click to restore the default value.");
        } else {
            ImGui::Dummy({Constants::UI::CHANGED_MARK_WIDTH, height});
        }

        ImGui::SameLine(0, 0);
        const float labelWidth = width * Constants::UI::LABEL_WIDTH_RATIO - Constants::UI::CHANGED_MARK_WIDTH;
        ImGui::Dummy({labelWidth, height});
        labelHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList *draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(min, max, true);
        draw->AddText({min.x, min.y + (height - ImGui::GetTextLineHeight()) / 2}, ImGui::GetColorU32(ImGuiCol_Text),
                      label);
        draw->PopClipRect();

        ImGui::SameLine(0, 6);
        ImGui::SetNextItemWidth(-FLT_MIN);
        return true;
    }

    bool SettingsPanel::endRow(const void *value, const size_t size, const bool changed) {
        ImGui::PopID();
        if (changed && value != nullptr) {
            const Settings &settings = *reinterpret_cast<const Settings *>(settingsBegin);
            if (isInside(value, &settings.shader, sizeof(ShaderSettings)))
                editedValues.insert_or_assign(value, size);

            const bool required = isInside(value, &settings.fractal, sizeof(FractalSettings)) ||
                                  isInside(value, &settings.render.computeShader, sizeof(RndComputeShader));
            // they do not change the current image
            recomputeRequired |= required && value != &settings.fractal.general.threads &&
                                 value != &settings.fractal.reference.reuse;
        }
        return changed;
    }

    void SettingsPanel::help(const char *description) {
        if (helpAvailable && labelHovered) {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * Constants::UI::HELP_WIDTH_RATIO);
            ImGui::TextUnformatted(description);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        helpAvailable = false;
    }

    void SettingsPanel::text(const char *format, ...) {
        helpAvailable = false;
        if (isSearching())
            return;
        va_list args;
        va_start(args, format);
        ImGui::PushTextWrapPos(0);
        ImGui::TextV(format, args);
        ImGui::PopTextWrapPos();
        va_end(args);
        helpAvailable = true;
        labelHovered = ImGui::IsItemHovered();
    }

    bool SettingsPanel::button(const char *label, const ImVec2 &size, const bool primary) {
        helpAvailable = matches(label);
        if (!helpAvailable)
            return false;
        openCardWindow(currentCard);
        if (primary)
            ImGui::PushStyleColor(ImGuiCol_Button, Constants::UI::ACCENT_COLOR);
        const bool clicked = ImGui::Button(label, size);
        if (primary)
            ImGui::PopStyleColor();
        labelHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        return clicked;
    }

    bool SettingsPanel::checkbox(const char *label, bool *value) {
        bool changed = false;
        if (!beginRow(label, value, sizeof(bool), changed))
            return false;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                             ImGui::GetFrameHeight() * Constants::UI::SWITCH_WIDTH_RATIO);
        if (toggleSwitch("##value", *value)) {
            *value = !*value;
            changed = true;
        }
        return endRow(value, sizeof(bool), changed);
    }

    bool SettingsPanel::sliderFloat(const char *label, float *value, const float min, const float max,
                                    const char *format, const ImGuiSliderFlags flags) {
        return row(label, value, sizeof(float),
                   [&] { return ImGui::SliderFloat("##value", value, min, max, format, flags); });
    }

    bool SettingsPanel::sliderFloat2(const char *label, float *value, const float min, const float max,
                                     const char *format, const ImGuiSliderFlags flags) {
        return row(label, value, sizeof(float) * 2,
                   [&] { return ImGui::SliderFloat2("##value", value, min, max, format, flags); });
    }

    bool SettingsPanel::sliderFloat3(const char *label, float *value, const float min, const float max,
                                     const char *format, const ImGuiSliderFlags flags) {
        return row(label, value, sizeof(float) * 3,
                   [&] { return ImGui::SliderFloat3("##value", value, min, max, format, flags); });
    }

    bool SettingsPanel::sliderInt(const char *label, int *value, const int min, const int max, const char *format,
                                  const ImGuiSliderFlags flags) {
        return row(label, value, sizeof(int),
                   [&] { return ImGui::SliderInt("##value", value, min, max, format, flags); });
    }

    bool SettingsPanel::sliderInt3(const char *label, int *value, const int min, const int max) {
        return row(label, value, sizeof(int) * 3, [&] { return ImGui::SliderInt3("##value", value, min, max); });
    }

    bool SettingsPanel::sliderScalar(const char *label, const ImGuiDataType type, void *value, const void *min,
                                     const void *max) {
        return row(label, value, getSize(type), [&] { return ImGui::SliderScalar("##value", type, value, min, max); });
    }

    bool SettingsPanel::dragFloat(const char *label, float *value, const float speed, const float min, const float max,
                                  const char *format, const ImGuiSliderFlags flags) {
        return row(label, value, sizeof(float),
                   [&] { return ImGui::DragFloat("##value", value, speed, min, max, format, flags); });
    }

    bool SettingsPanel::dragFloatRange2(const char *label, float *begin, float *end, const float speed, const float min,
                                        const float max, const char *format, const char *formatMax,
                                        const ImGuiSliderFlags flags) {
        bool changed = false;
        // two values are adjacent in the settings
        const size_t size = end == begin + 1 ? sizeof(float) * 2 : sizeof(float);
        if (!beginRow(label, begin, size, changed))
            return false;
        changed |= ImGui::DragFloatRange2("##value", begin, end, speed, min, max, format, formatMax, flags);
        return endRow(begin, size, changed);
    }

    bool SettingsPanel::inputFloat(const char *label, float *value) {
        return row(label, value, sizeof(float), [&] { return ImGui::InputFloat("##value", value); });
    }

    bool SettingsPanel::inputDouble(const char *label, double *value) {
        return row(label, value, sizeof(double), [&] { return ImGui::InputDouble("##value", value); });
    }

    bool SettingsPanel::inputInt(const char *label, int *value) {
        return row(label, value, sizeof(int), [&] { return ImGui::InputInt("##value", value); });
    }

    bool SettingsPanel::inputScalar(const char *label, const ImGuiDataType type, void *value) {
        return row(label, value, getSize(type), [&] { return ImGui::InputScalar("##value", type, value); });
    }

    bool SettingsPanel::inputScalarN(const char *label, const ImGuiDataType type, void *value, const int count) {
        return row(label, value, getSize(type) * count,
                   [&] { return ImGui::InputScalarN("##value", type, value, count); });
    }

    bool SettingsPanel::inputText(const char *label, std::string *value) {
        bool changed = false;
        if (!beginRow(label, nullptr, 0, changed))
            return false;
        return endRow(nullptr, 0, ImGui::InputText("##value", value));
    }

    bool SettingsPanel::colorEdit3(const char *label, float *value, const ImGuiColorEditFlags flags) {
        return row(label, value, sizeof(float) * 3,
                   [&] { return ImGui::ColorEdit3("##value", value, flags | ImGuiColorEditFlags_NoLabel); });
    }

    bool SettingsPanel::colorEdit4(const char *label, float *value, const ImGuiColorEditFlags flags) {
        return row(label, value, sizeof(float) * 4,
                   [&] { return ImGui::ColorEdit4("##value", value, flags | ImGuiColorEditFlags_NoLabel); });
    }

} // namespace merutilm::rff2
