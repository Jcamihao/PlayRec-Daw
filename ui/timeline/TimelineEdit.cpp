// Edição na timeline (design Ed*, FolhaEdicao): marca de corte, menus de botão direito, avisos, área de
// transferência e atalhos. Parte de TimelineView; o resto da tela está em TimelineView.cpp.
#include "ui/timeline/TimelineView.h"

#include "core/Beats.h"
#include "engine/Backend.h"
#include "ui/timeline/TimelineBody.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/widgets/ContextMenu.h"
#include "ui/widgets/Notice.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr double kBeatsPerBar = 4.0;

juce::String utf8(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}
}  // namespace

void TimelineView::setMark(Id track, double bars)
{
    mark_ = Mark{track, edit::snapBeat(bars * kBeatsPerBar) / kBeatsPerBar};
    body_->repaint();
}

void TimelineView::noteClipClick(Id clip, double bars)
{
    const int row = indexOfClipRow(clip);
    if (row >= 0) {
        setMark(rows_[static_cast<std::size_t>(row)].id, bars);
    }
}

// Clique no vazio de uma faixa: marca o ponto; com o botão direito, abre o menu da área.
void TimelineView::clickLane(Id track, double bars, bool popup)
{
    clearSelection();
    setMark(track, bars);
    if (popup) {
        openContextMenu(edit::MenuCase::empty, track, getMouseXYRelative());
    }
}

bool TimelineView::isRecording() const
{
    const auto state = backend_.transport().state();
    return state.ok() && state.value() == TransportState::recording;
}

bool TimelineView::blockedByRecording()
{
    if (!isRecording()) {
        return false;
    }
    showNotice(edit::Notice::recording);
    return true;
}

void TimelineView::showNotice(edit::Notice kind, const std::string& names)
{
    closeNotice();
    const auto text = edit::noticeFor(kind, names);
    notice_ = std::make_unique<Notice>(utf8(text.title), utf8(text.body), utf8(text.action), utf8(text.shortcut));
    juce::Component::SafePointer<TimelineView> self{this};
    notice_->onClose = [self] {
        juce::MessageManager::callAsync([self] {
            if (self != nullptr) {
                self->closeNotice();
            }
        });
    };
    if (kind == edit::Notice::cutTrack) {
        notice_->onAction = [this] { copySelection(); };
    } else if (kind == edit::Notice::recording) {
        notice_->onAction = [this] {
            report(backend_.transport().stop());
            refresh();
        };
    }
    addAndMakeVisible(*notice_);
    placeNotice();
    notice_->toFront(false);
}

void TimelineView::closeNotice()
{
    notice_.reset();
}

// Embaixo da timeline, no meio da janela (design: left 50%).
void TimelineView::placeNotice()
{
    if (notice_ == nullptr) {
        return;
    }
    const auto* top = getTopLevelComponent();
    const int centre = getLocalPoint(top, juce::Point<int>{top->getWidth() / 2, 0}).x;
    const int x = std::clamp(centre - Notice::kWidth / 2, 8, std::max(8, getWidth() - Notice::kWidth - 8));
    const int y = getHeight() - static_cast<int>(draw::kMasterH + draw::kTimeH) - notice_->getHeight() - 8;
    notice_->setBounds(x, std::max(0, y), Notice::kWidth, notice_->getHeight());
}

void TimelineView::openContextMenu(edit::MenuCase kind, Id target, juce::Point<int> at)
{
    closeOverlay();
    closeNotice();
    edit::MenuContext context;
    context.kind = kind;
    context.recording = isRecording();
    if (const auto board = backend_.clipboard().kind(); board.ok()) {
        context.clipboard = board.value();
    }
    if (mark_) {
        context.where = edit::positionLabel(mark_->bars * kBeatsPerBar);
    }

    juce::String title;
    if (kind == edit::MenuCase::clip || kind == edit::MenuCase::clips) {
        const auto ids = clipSelection();
        std::set<Id> spanned;
        for (const auto id : ids) {
            const int index = indexOfClipRow(id);
            if (index < 0) {
                continue;
            }
            const auto& row = rows_[static_cast<std::size_t>(index)];
            spanned.insert(row.id);
            context.midi = context.midi || row.kind == TrackKind::midi;
        }
        context.count = static_cast<int>(ids.size());
        context.tracksSpanned = static_cast<int>(spanned.size());
        const int index = indexOfClipRow(target);
        if (index < 0) {
            return;
        }
        context.audio = rows_[static_cast<std::size_t>(index)].kind == TrackKind::audio;
        if (kind == edit::MenuCase::clips) {
            title = juce::String{context.count} + " clipes em "
                    + (spanned.size() == 1 ? rows_[static_cast<std::size_t>(index)].name
                                           : juce::String{context.tracksSpanned} + " faixas");
        } else {
            title = clipName(target);
        }
    } else {
        const int index = indexOfRow(target);
        if (index < 0) {
            return;
        }
        const auto& row = rows_[static_cast<std::size_t>(index)];
        if (kind == edit::MenuCase::tracks) {
            const auto ids = selection();
            context.count = static_cast<int>(ids.size());
            for (const auto id : ids) {
                context.inGroup = context.inGroup || rows_[static_cast<std::size_t>(indexOfRow(id))].child;
            }
            title = juce::String{context.count} + " faixas marcadas";
        } else {
            context.inGroup = row.child;
            context.expanded = row.mode == 2;
            context.collapsed = row.type == RowType::group ? row.shut : row.mode == 0;
            context.input = row.hasInput ? row.input.toStdString() : std::string{};
            if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
                for (const auto& track : tracks.value()) {
                    if (track.id == target) {
                        context.stem = track.stem;
                    }
                }
            }
            context.midi = row.type == RowType::track && row.kind == TrackKind::midi;
            title = kind == edit::MenuCase::empty && mark_ ? row.name + ", " + utf8(context.where) : row.name;
        }
    }

    std::vector<ContextMenu::Item> items;
    for (const auto& item : edit::menuFor(context)) {
        const auto action = item.action;
        items.push_back({utf8(item.label), utf8(item.shortcut), utf8(item.note), item.enabled, item.separated,
                         item.shortcut == ">" && action != edit::Action::colour && action != edit::Action::icon,  // a janela substitui o menu
                         [this, action, target] { runMenuAction(action, target); }});
    }
    auto menu = std::make_unique<ContextMenu>(title, context.recording ? utf8(edit::kRecordingBanner) : juce::String{},
                                              std::move(items));
    juce::Component::SafePointer<juce::Component> safe{menu.get()};
    menu->onDone = [this, safe] {
        juce::MessageManager::callAsync([this, safe] {
            if (safe != nullptr) {
                closeOverlay(safe.getComponent());
            }
        });
    };
    const auto spot = menu->placeAt(at, getLocalBounds());
    overlayTarget_ = target;
    showOverlay(std::move(menu), spot);
}

void TimelineView::runMenuAction(edit::Action action, Id target)
{
    using edit::Action;
    switch (action) {
        case Action::editor:
            if (onOpenEditor) {
                onOpenEditor(target);
            }
            break;
        case Action::copy: copySelection(); break;
        case Action::duplicate: duplicateSelection(); break;
        case Action::cut: cutSelection(); break;
        case Action::paste: pasteAtMark(); break;
        case Action::split: splitAtMark(); break;
        case Action::join: joinSelection(); break;
        case Action::colour:
            openOverlay(indexOfClipRow(target) >= 0 ? Overlay::colourClip : Overlay::colourTrack, target);
            break;
        case Action::stems:
            if (onSeparateStems) {
                onSeparateStems(target);
            }
            break;
        case Action::detail:
            if (onDetailStem) {
                onDetailStem(target);
            }
            break;
        case Action::remove: deleteSelection(); break;
        case Action::rename: beginRename(target); break;
        case Action::group: groupSelection(); break;
        case Action::ungroup: ungroupSelection(); break;
        case Action::leaveGroup: ungroupTrack(target); break;
        case Action::expand: {
            const bool expanded = modes_.count(target) > 0 && modes_[target] == 2;
            modes_[target] = expanded ? 1 : 2;
            refresh();
            break;
        }
        case Action::collapse: {
            const int index = indexOfRow(target);
            if (index >= 0 && rows_[static_cast<std::size_t>(index)].type == RowType::group) {
                toggleGroupCollapsed(target);
            } else {
                toggleTrackCollapsed(target);
            }
            break;
        }
        case Action::input: openOverlay(Overlay::inputMenu, target); break;
        case Action::automation: openOverlay(Overlay::autoMenu, target); break;
        case Action::icon: openOverlay(Overlay::iconTrack, target); break;
        case Action::timbre: openOverlay(Overlay::timbreMenu, target); break;
        case Action::instrument: {
            const int index = indexOfRow(target);
            if (index >= 0 && onInstrumentMenu) {
                const int y = static_cast<int>(draw::kTopH + rowTop(static_cast<std::size_t>(index))) - viewport_.getViewPositionY();
                onInstrumentMenu(target, {static_cast<int>(headerX()) + 262, y + 44});
            }
            break;
        }
    }
}

// Faixas marcadas que não são grupo (só elas vão para a área de transferência).
std::vector<Id> TimelineView::trackSelection() const
{
    std::vector<Id> ids;
    for (const auto id : selection()) {
        const int index = indexOfRow(id);
        if (index >= 0 && rows_[static_cast<std::size_t>(index)].type == RowType::track) {
            ids.push_back(id);
        }
    }
    return ids;
}

void TimelineView::copySelection()
{
    const auto clips = clipSelection();
    const auto tracks = trackSelection();
    if (!clips.empty()) {
        report(backend_.clipboard().copyClips(clips));
    } else if (!tracks.empty()) {
        report(backend_.clipboard().copyTracks(tracks));
    }
}

void TimelineView::cutSelection()
{
    const auto clips = clipSelection();
    if (clips.empty() && trackSelection().empty()) {
        return;
    }
    if (blockedByRecording()) {
        return;
    }
    if (clips.empty()) {
        showNotice(edit::Notice::cutTrack);
        return;
    }
    int top = static_cast<int>(rows_.size());
    double first = 1.0e12;
    for (const auto id : clips) {
        const int index = indexOfClipRow(id);
        if (index < 0) {
            continue;
        }
        if (rows_[static_cast<std::size_t>(index)].kind == TrackKind::midi) {
            showNotice(edit::Notice::cutMidi);
            return;
        }
        top = std::min(top, index);
        for (const auto& paint : rows_[static_cast<std::size_t>(index)].clips) {
            if (paint.id == id) {
                first = std::min(first, paint.startBars);
            }
        }
    }
    const auto cut = backend_.clipboard().cutClips(clips);
    report(cut);
    if (cut.ok()) {
        selectedClip_.reset();
        clipMarks_.clear();
        if (top < static_cast<int>(rows_.size())) {
            mark_ = Mark{rows_[static_cast<std::size_t>(top)].id, first};  // recortar e colar volta ao mesmo lugar
        }
    }
    refresh();
}

// Selos "Colado" e "Nova": valem até `ms` depois; o timer da tela apaga.
void TimelineView::markPasted(const std::vector<Id>& clips, const std::vector<Id>& tracks, double ms)
{
    pastedClips_.insert(clips.begin(), clips.end());
    pastedTracks_.insert(tracks.begin(), tracks.end());
    pastedUntil_ = juce::Time::getMillisecondCounterHiRes() + ms;
    startTimerHz(60);
    body_->repaint();
}

// Os colados ou duplicados ficam escolhidos.
void TimelineView::chooseClips(const std::vector<Id>& clips)
{
    marked_.clear();
    selectedRow_.reset();
    clipMarks_.clear();
    selectedClip_.reset();
    if (!clips.empty()) {
        selectedClip_ = clips.front();
        if (clips.size() > 1) {
            clipMarks_.insert(clips.begin(), clips.end());
        }
    }
    refresh();
}

void TimelineView::chooseTracks(const std::vector<Id>& tracks)
{
    clearSelection();
    marked_.insert(tracks.begin(), tracks.end());
    if (!tracks.empty()) {
        selectedRow_ = tracks.front();
    }
    refresh();
}

// Clipe entra na marca (sem marca: na agulha, na faixa escolhida). Faixa entra no fim da lista.
void TimelineView::pasteAtMark()
{
    const auto board = backend_.clipboard().kind();
    if (!board.ok()) {
        report(board.error());
        return;
    }
    if (board.value() == ClipboardKind::empty || blockedByRecording()) {
        return;
    }
    if (board.value() == ClipboardKind::track) {
        const auto pasted = backend_.clipboard().pasteTracks();
        if (!pasted.ok()) {
            report(pasted.error());
            return;
        }
        refresh();
        chooseTracks(pasted.value());
        markPasted({}, pasted.value());
        viewport_.setViewPosition(0, std::max(0, body_->getHeight() - viewport_.getHeight()));
        return;
    }
    std::optional<Id> track = mark_ && indexOfRow(mark_->track) >= 0 ? std::optional<Id>{mark_->track} : selectedTrack();
    if (!track) {
        report(Error{"clique numa faixa para marcar onde colar"});
        return;
    }
    const double bars = mark_ ? mark_->bars : std::max(0.0, static_cast<double>(cursorBars_));
    const auto pasted = backend_.clipboard().pasteClips(*track, Beats{bars * kBeatsPerBar});
    if (pasted.ok()) {
        chooseClips(pasted.value());
        markPasted(pasted.value(), {});
    } else if (pasted.error().message == kPasteKindMismatch) {
        showNotice(edit::Notice::wrongKind);
    } else {
        report(pasted.error());
    }
}

// Ctrl+E: corta só o clipe que está embaixo da marca; o pedaço da direita fica escolhido.
void TimelineView::splitAtMark()
{
    if (blockedByRecording()) {
        return;
    }
    const int index = mark_ ? indexOfRow(mark_->track) : -1;
    if (index >= 0) {
        for (const auto& paint : rows_[static_cast<std::size_t>(index)].clips) {
            if (paint.startBars < mark_->bars && paint.startBars + paint.lengthBars > mark_->bars) {
                const auto split = backend_.clips().split(paint.id, Beats{mark_->bars * kBeatsPerBar});
                if (split.ok()) {
                    chooseClips({split.value()});
                } else {
                    report(split.error());
                }
                return;
            }
        }
    }
    showNotice(edit::Notice::noMark);
}

void TimelineView::joinSelection()
{
    const auto ids = clipSelection();
    if (ids.empty() || blockedByRecording()) {
        return;
    }
    std::vector<std::string> names;
    std::set<Id> spanned;
    for (const auto id : ids) {
        const int index = indexOfClipRow(id);
        if (index >= 0 && spanned.insert(rows_[static_cast<std::size_t>(index)].id).second) {
            names.push_back(rows_[static_cast<std::size_t>(index)].name.toStdString());
        }
    }
    if (spanned.size() > 1) {
        showNotice(edit::Notice::differentTracks, edit::listNames(names));
        return;
    }
    if (ids.size() < 2) {
        showNotice(edit::Notice::oneClip);
        return;
    }
    const auto joined = backend_.clips().consolidate(ids);
    if (!joined.ok()) {
        report(joined.error());
        return;
    }
    chooseClips({joined.value()});
}

void TimelineView::duplicateSelection()
{
    const auto clips = clipSelection();
    const auto tracks = trackSelection();
    if ((clips.empty() && tracks.empty()) || blockedByRecording()) {
        return;
    }
    const auto made = clips.empty() ? backend_.clipboard().duplicateTracks(tracks) : backend_.clipboard().duplicateClips(clips);
    if (!made.ok()) {
        report(made.error());
        return;
    }
    if (clips.empty()) {
        refresh();
        chooseTracks(made.value());
        markPasted({}, made.value());
    } else {
        chooseClips(made.value());
        markPasted(made.value(), {});
    }
}

// Del: os clipes marcados, ou as faixas marcadas.
void TimelineView::deleteSelection()
{
    const auto clips = clipSelection();
    if ((clips.empty() && selection().empty()) || blockedByRecording()) {
        return;
    }
    if (clips.empty()) {
        removeSelection();
        return;
    }
    report(backend_.clips().removeAll(clips));
    selectedClip_.reset();
    clipMarks_.clear();
    refresh();
}

// Estados do design para o --snapshot, sobre o projeto de exemplo.
void TimelineView::applyEditScene(Scene scene)
{
    const RowPaint* audio = nullptr;
    const RowPaint* other = nullptr;
    for (const auto& row : rows_) {
        if (row.type != RowType::track || row.clips.empty()) {
            continue;
        }
        if (row.kind == TrackKind::audio && row.clips.size() > 1 && audio == nullptr) {
            audio = &row;
        } else if (other == nullptr) {
            other = &row;
        }
    }
    if (audio == nullptr || other == nullptr) {
        return;
    }
    const Id track = audio->id;
    const Id first = audio->clips[0].id;
    const Id second = audio->clips[1].id;
    const Id foreign = other->clips[0].id;
    const double middle = audio->clips[0].startBars + audio->clips[0].lengthBars * 0.5;
    const double gap = audio->clips.back().startBars + audio->clips.back().lengthBars + 1.0;  // depois do último clipe
    const juce::Point<int> at{juce::roundToInt(xOfBars(middle)), getHeight() / 3};
    selectClip(first);
    setMark(track, middle);
    switch (scene) {
        case Scene::editClip:
            openContextMenu(edit::MenuCase::clip, first, at);
            break;
        case Scene::editMark:  // 1024x600: menu do clipe no ponto do mockup EdMinimaMarca
            openContextMenu(edit::MenuCase::clip, first, {208, 130});
            break;
        case Scene::editClips:
            toggleClipMark(second);
            openContextMenu(edit::MenuCase::clips, first, at);
            break;
        case Scene::editClipsMin:  // 1024x600: ponto do mockup EdMinima
            toggleClipMark(second);
            if (audio->clips.size() > 2) {
                toggleClipMark(audio->clips[2].id);  // o mockup tem três clipes marcados
            }
            openContextMenu(edit::MenuCase::clips, first, {420, 150});
            break;
        case Scene::editClipsTheme:  // temas Marinho, Realeza e Royal: ponto do mockup EdMarinho
            toggleClipMark(second);
            if (audio->clips.size() > 2) {
                toggleClipMark(audio->clips[2].id);
            }
            openContextMenu(edit::MenuCase::clips, first, {1300, 450});
            break;
        case Scene::editTracks: {  // 1024x600: três faixas marcadas, menu no ponto do mockup EdMinimaFaixas
            clearSelection();
            std::optional<Id> target;
            int marked = 0;
            for (const auto& row : rows_) {
                if (row.type == RowType::track && marked < 3) {
                    marked_.insert(row.id);
                    target = target ? target : std::optional<Id>{row.id};
                    ++marked;
                }
            }
            refresh();
            if (target) {
                openContextMenu(edit::MenuCase::tracks, *target, {490, 330});
            }
            break;
        }
        case Scene::editEmpty:
            clearSelection();
            setMark(track, gap);
            openContextMenu(edit::MenuCase::empty, track, {juce::roundToInt(xOfBars(gap)), getHeight() / 3});
            break;
        case Scene::editPasted:
            // snapshot: selos fixos, sem expirar (mockups EdClipeColado e EdFaixaColada)
            selectClip(second);
            markPasted({second}, {other->id}, 1.0e12);
            break;
        case Scene::editRecording:  // mockups EdAvisoGravando e EdMinimaAviso: aviso forçado, sem gravar
            clearSelection();
            showNotice(edit::Notice::recording);
            break;
        case Scene::editCutNotice:  // mockup EdAvisoRecortar: faixa escolhida e Ctrl+X
            clearSelection();
            selectedRow_ = track;
            refresh();
            cutSelection();
            break;
        case Scene::editCut:  // mockup EdCortado: Ctrl+E na marca
            splitAtMark();
            break;
        case Scene::editJoined:  // mockup EdConsolidaDepois: Ctrl+J nos dois clipes
            toggleClipMark(second);
            joinSelection();
            break;
        default:
            toggleClipMark(foreign);
            joinSelection();
            break;
    }
}

// Atalhos de edição (design FolhaAtalhos). Não agem com campo de texto focado.
bool TimelineView::editKey(const juce::KeyPress& key)
{
    if (dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) != nullptr) {
        return false;
    }
    const auto mods = key.getModifiers();
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (removeSelectedAutoPoint()) {
            return true;
        }
        if (clipSelection().empty() && selection().empty()) {
            return false;
        }
        deleteSelection();
        return true;
    }
    if (!mods.isCtrlDown() || mods.isAltDown()) {
        return false;
    }
    const auto letter = juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode()));
    if (letter == 'G') {
        if (blockedByRecording()) {
            return true;
        }
        if (mods.isShiftDown()) {
            ungroupSelection();
        } else if (selection().size() >= 2) {
            groupSelection();
        } else {
            showNotice(edit::Notice::oneTrack);
        }
        return true;
    }
    if (mods.isShiftDown()) {
        return false;
    }
    switch (letter) {
        case 'C': copySelection(); return true;
        case 'X': cutSelection(); return true;
        case 'V': pasteAtMark(); return true;
        case 'E': splitAtMark(); return true;
        case 'J': joinSelection(); return true;
        case 'D': duplicateSelection(); return true;
        case 'A': selectAllTracks(); return true;
        default: return false;
    }
}
}  // namespace daw::ui
