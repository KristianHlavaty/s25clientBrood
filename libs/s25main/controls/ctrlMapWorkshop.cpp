// SPDX-License-Identifier: GPL-2.0-or-later

#include "ctrlMapWorkshop.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "RttrConfig.h"
#include "WindowManager.h"
#include "addons/AddonBroodGraphics.h"
#include "controls/ctrlButton.h"
#include "controls/ctrlCheck.h"
#include "controls/ctrlComboBox.h"
#include "controls/ctrlEdit.h"
#include "controls/ctrlGeneratorPreview.h"
#include "controls/ctrlProgress.h"
#include "controls/ctrlText.h"
#include "controls/ctrlTextButton.h"
#include "files.h"
#include "ogl/glFont.h"
#include "ingameWindows/iwEnvironment.h"
#include "ingameWindows/iwMapGenerator.h"
#include "gameData/WorldDescription.h"
#include "mapGenerator/GeneratedMapIO.h"
#include "mapGenerator/Harbors.h"
#include "mapGenerator/RandomMap.h"
#include "mapGenerator/Resources.h"
#include "mapGenerator/Terrain.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "s25util/colors.h"
#include <initializer_list>
#include <random>

namespace {
enum
{
    NameLabel, Name, SeedLabel, Seed, Preview, Status, Hint, Passes, Environment, Reroll, Save, RichnessLabel, Richness,
    PatternLabel, Pattern, VariationLabel, Variation, ChallengeLabel, Challenge, ClearingLabel, Clearing, ChannelsLabel, Channels, SceneryLabel, Scenery, Cover,
    DistanceLabel, Distance, HarborSites, FirstLayer
};

unsigned newSeed()
{
    std::random_device random;
    return std::uniform_int_distribution<unsigned>(10000000, 99999999)(random);
}

constexpr const char* tips[] = {
  "Scroll to zoom, drag to pan, double-click to reset", "Player starts before lobby rules", "Harbor points with sea access",
  "Gold deposits", "Iron deposits", "Coal deposits", "Underground granite", "Fish deposits",
  "Groundwater under default rules", "Trees and palms", "Surface stone piles", "Animal spawns before lobby rules",
  "Open ground where a farmer can sow at map start", "Military sites need owned land and room for a flag",
  "Decorative objects on open ground and along the coast"};
static_assert(std::size(tips) == ctrlGeneratorPreview::numLayers);
} // namespace

ctrlMapWorkshop::ctrlMapWorkshop(iwMapGenerator& owner, unsigned id, std::shared_ptr<const WorldDescription> world)
    : ctrlGroup(&owner, id), owner(owner), world(std::move(world))
{
    constexpr auto grey = TextureColor::Grey;
    constexpr auto green = TextureColor::Green2;
    addText(NameLabel, DrawPoint(270, 34), _("Map name"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addEdit(Name, DrawPoint(358, 29), Extent(220, 24), grey, NormalFont, 23);
    addText(SeedLabel, DrawPoint(592, 34), _("Seed"), COLOR_YELLOW, FontStyle{}, NormalFont);
    auto* seed = addEdit(Seed, DrawPoint(640, 29), Extent(106, 24), grey, NormalFont, 8);
    seed->setType(EditType::Number);
    seed->setText(newSeed());
    seed->setNotify();
    defaultName = "World " + seed->getText();
    getCtrl<ctrlEdit>(Name)->setText(defaultName);

    preview = addCtrl(std::make_unique<ctrlGeneratorPreview>(this, Preview, DrawPoint(270, 88), Extent(476, 291)));
    addText(Status, DrawPoint(508, 411), "", COLOR_YELLOW, FontStyle::CENTER, NormalFont)->setMaxWidth(476);
    for(unsigned i = 0; i < ctrlGeneratorPreview::numLayers; ++i)
    {
        const unsigned row = i < 7 ? 0 : 1;
        const unsigned width = row ? 60 : 68;
        const DrawPoint pos(270 + (i - 7 * row) * width, 435 + row * 29);
        addTextButton(FirstLayer + i, pos, Extent(width - 4, 25), grey, ctrlGeneratorPreview::layerName(i), SmallFont);
    }
    addText(Hint, DrawPoint(508, 499), "", COLOR_YELLOW, FontStyle::CENTER, NormalFont)->setMaxWidth(476);
    const auto* granite = owner.getCtrl<ctrlProgress>(iwMapGenerator::ID_pgGraniteRatio);
    const auto option = [&](unsigned label, unsigned id, int y, const char* title,
                            std::initializer_list<const char*> choices, unsigned initial = 0) {
        addText(label, DrawPoint(20, y + 5), title, COLOR_YELLOW, FontStyle{}, NormalFont);
        auto* field = addComboBox(id, DrawPoint(granite->getPos().x, y), granite->getSize(), grey, NormalFont, 155);
        for(const auto* choice : choices)
            field->addItem(choice);
        field->setSelection(initial);
    };
    option(PatternLabel, Pattern, 180, _("Terrain"),
           {_("Classic"), _("Caldera"), _("Rift"), _("Archipelago"), _("Highlands"), _("Labyrinth"),
            _("Delta"), _("Fjords"), _("Crown")});
    option(VariationLabel, Variation, 205, _("Variation"),
           {_("Smooth"), _("Gentle"), _("Natural"), _("Rugged"), _("Wild")}, 2);
    option(ChallengeLabel, Challenge, 230, _("Challenge"),
           {_("Normal"), _("Black Forest"), _("Stone Siege"), _("Mosaic")});
    option(ClearingLabel, Clearing, 255, _("Clearing"),
           {_("4 tiles"), _("5 tiles"), _("6 tiles"), _("7 tiles"), _("8 tiles"), _("9 tiles")}, 1);
    option(RichnessLabel, Richness, 380, _("Ore yield:"), {_("Mixed 1-7"), _("Low 1-3"), _("Rich 5-7"), _("Full 7")});
    addText(ChannelsLabel, DrawPoint(270, 65), _("River style"), COLOR_YELLOW, FontStyle{}, NormalFont);
    auto* channels = addComboBox(Channels, DrawPoint(370, 60), Extent(132, 21), grey, NormalFont, 85);
    for(const auto* name : {_("Classic"), _("Tributaries"), _("Braided")})
        channels->addItem(name);
    channels->setSelection(0);
    addText(SceneryLabel, DrawPoint(515, 65), _("Scenery"), COLOR_YELLOW, FontStyle{}, NormalFont);
    auto* scenery = addComboBox(Scenery, DrawPoint(614, 60), Extent(132, 21), grey, NormalFont, 85);
    for(const auto* name : {_("Off"), _("Light"), _("Natural"), _("Dense")})
        scenery->addItem(name);
    scenery->setSelection(2);
    addCheckBox(Cover, DrawPoint(270, 383), Extent(152, 22), grey, _("Mountain cover"), NormalFont)
      ->setTooltip(_("Allow trees and stone piles on mining slopes. Clear obstacles to build mines."));
    auto* harbors = addCheckBox(HarborSites, DrawPoint(428, 383), Extent(104, 22), grey, _("Harbors"), NormalFont);
    harbors->setChecked(true);
    harbors->setTooltip(_("Include harbor sites. Without them, players on separate islands may be isolated."));
    addText(DistanceLabel, DrawPoint(542, 388), _("HQ spacing"), COLOR_YELLOW, FontStyle{}, NormalFont);
    auto* distance = addComboBox(Distance, DrawPoint(637, 383), Extent(109, 22), grey, NormalFont, 85);
    for(const auto* name : {_("Close"), _("Normal"), _("Distant"), _("Extreme")})
        distance->addItem(name);
    distance->setSelection(static_cast<unsigned>(rttr::mapGenerator::StartDistance::Normal));
    selectLayer(0);
    addCheckBox(Passes, DrawPoint(20, 475), Extent(230, 23), grey, _("Mountain passes"), NormalFont)
      ->setTooltip(_("Replace blocked peaks with walkable rock and clear outpost sites on wide ridges."));
    GlobalGameSettings settings;
    settings.loadSettings();
    addTextButton(Environment, DrawPoint(20, 502), Extent(230, 23), green, "", NormalFont,
                  _("Choose environment graphics for this preview only. Set the match graphics in the lobby."));
    setPreviewStyle(settings.getSelection(AddonId::BROOD_GRAPHICS));
    addTextButton(Reroll, DrawPoint(270, 529), Extent(232, 25), green, _("New seed"), NormalFont,
                  _("Generate another map with the same settings"));
    addTextButton(Save, DrawPoint(514, 529), Extent(232, 25), green, _("Save map"), NormalFont,
                  _("Save and select this map under Own maps"));
}

void ctrlMapWorkshop::showStatus(const std::string& text, bool error)
{
    auto* label = getCtrl<ctrlText>(Status);
    label->setText(text);
    label->setTextColor(error ? COLOR_ORANGE : COLOR_YELLOW);
}

void ctrlMapWorkshop::updateOptions()
{
    const bool classic = getCtrl<ctrlComboBox>(Pattern)->getSelection().value() == 0;
    const bool normal = getCtrl<ctrlComboBox>(Challenge)->getSelection().value() == 0;
    getCtrl<ctrlComboBox>(Variation)->setVisible(!classic);
    getCtrl<ctrlText>(VariationLabel)->setText(classic ? _("Variation: automatic") : _("Variation"));
    getCtrl<ctrlComboBox>(Clearing)->setVisible(!normal);
    getCtrl<ctrlText>(ClearingLabel)->setText(normal ? _("Clearing: automatic") : _("Clearing"));
}

void ctrlMapWorkshop::requestPreview()
{
    updateOptions();
    const auto settings = owner.readSettings();
    const bool landOnly = settings.style == rttr::mapGenerator::MapStyle::Land;
    const bool separateIslands = settings.style == rttr::mapGenerator::MapStyle::Water
                                 && getCtrl<ctrlComboBox>(Pattern)->getSelection().value() == 0;
    getCtrl<ctrlComboBox>(Distance)->setVisible(!separateIslands);
    const bool ports = getCtrl<ctrlCheck>(HarborSites)->isChecked();
    getCtrl<ctrlText>(DistanceLabel)->setText(separateIslands ? (ports ? _("Starts: one per island") : _("Isolated island starts"))
                                                            : _("HQ spacing"));
    owner.getCtrl<ctrlComboBox>(iwMapGenerator::ID_cbIslands)->setVisible(!landOnly);
    owner.getCtrl<ctrlText>(iwMapGenerator::ID_txtIslands)->setText(
      landOnly ? _("Islands unavailable on land") : _("Islands"));
    const auto size = settings.size;
    const bool giant = unsigned(size.x) * size.y > 512u * 512u;
    pending = std::chrono::steady_clock::now() + std::chrono::milliseconds(giant ? 650 : 180);
    current.clear();
    setPreviewStyle(*previewStyle);
    preview->setVisible(false);
    getCtrl<ctrlButton>(Save)->setEnabled(false);
    showStatus(giant ? _("Generating large map. Allow extra time to load.") : _("Generating map..."));
}

void ctrlMapWorkshop::msgPaintBefore()
{
    ctrlGroup::msgPaintBefore();
    if(!isVisible())
        return;

    try
    {
        if(job.valid())
        {
            if(job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            if(pending)
                job = {}; // Superseded, including any exception from the old settings.
            else
            {
                auto result = job.get();
                preview->setGeneratedMap(dynamic_cast<const libsiedler2::ArchivItem_Map&>(*result.archive[0]),
                                         result.harbors, result.outposts, std::move(result.fields));
                preview->setBroodEnvironment(effectiveStyle());
                current = std::move(result.archive);
                preview->setVisible(true);
                getCtrl<ctrlButton>(Save)->setEnabled();
                showStatus(preview->getSummary());
            }
        }
        if(!pending || std::chrono::steady_clock::now() < *pending)
            return;
        pending.reset();
        const auto text = getCtrl<ctrlEdit>(Seed)->getText();
        const unsigned seed = text.empty() ? 0u : std::stoul(text);
        if(!seed)
        {
            showStatus(_("Enter a seed from 1 to 99999999."), true);
            return;
        }
        auto settings = owner.readSettings();
        settings.pattern = static_cast<rttr::mapGenerator::TerrainPattern>(getCtrl<ctrlComboBox>(Pattern)->getSelection().value());
        settings.variation = getCtrl<ctrlComboBox>(Variation)->getSelection().value() * 25;
        settings.challenge = static_cast<rttr::mapGenerator::MapChallenge>(getCtrl<ctrlComboBox>(Challenge)->getSelection().value());
        settings.clearingRadius = getCtrl<ctrlComboBox>(Clearing)->getSelection().value() + 4;
        settings.oreRichness = static_cast<rttr::mapGenerator::OreRichness>(
          getCtrl<ctrlComboBox>(Richness)->getSelection().value());
        settings.riverStyle = static_cast<rttr::mapGenerator::RiverStyle>(getCtrl<ctrlComboBox>(Channels)->getSelection().value());
        constexpr unsigned densities[] = {0, 30, 60, 100};
        settings.scenery = densities[getCtrl<ctrlComboBox>(Scenery)->getSelection().value()];
        if(getCtrl<ctrlComboBox>(Distance)->isVisible())
            settings.startDistance =
              static_cast<rttr::mapGenerator::StartDistance>(getCtrl<ctrlComboBox>(Distance)->getSelection().value());
        settings.generateHarbors = getCtrl<ctrlCheck>(HarborSites)->isChecked();
        settings.mountainCover = getCtrl<ctrlCheck>(Cover)->isChecked();
        settings.mountainPasses = getCtrl<ctrlCheck>(Passes)->isChecked();
        // Capture owned data only. The future joins on destruction, even if the dialog closes mid-generation.
        job = std::async(std::launch::async, [settings, seed, data = world] {
            using namespace rttr::mapGenerator;
            RandomUtility rnd(seed);
            auto map = generateRandomMap(rnd, *data, settings);
            removeUnusableDeposits(map);
            return Result{map.createArchiv(), getUsableHarbors(map), std::move(map.mountainPasses),
                          getArableLand(map)};
        });
    } catch(const std::exception&)
    {
        showStatus(_("Cannot generate map. Try a larger size or a new seed."), true);
    }
}

unsigned ctrlMapWorkshop::effectiveStyle() const
{
    // Keep the preferred look when browsing other landscapes, restoring it on return.
    return environment::resolve(*previewStyle, world->get(owner.readSettings().type).s2Id + 1u);
}

void ctrlMapWorkshop::setPreviewStyle(unsigned style)
{
    *previewStyle = style;
    const auto resolved = effectiveStyle();
    getCtrl<ctrlTextButton>(Environment)->setText(std::string(_("Preview: ")) + AddonBroodGraphics::styleName(resolved));
    if(current.size())
        preview->setBroodEnvironment(resolved);
}

void ctrlMapWorkshop::msgCheckboxChange(unsigned id, bool)
{
    if(id == Passes || id == Cover || id == HarborSites)
        requestPreview();
}

void ctrlMapWorkshop::msgEditChange(unsigned id)
{
    if(id == Seed)
    {
        auto* name = getCtrl<ctrlEdit>(Name);
        if(name->getText() == defaultName)
        {
            defaultName = "World " + getCtrl<ctrlEdit>(Seed)->getText();
            name->setText(defaultName);
        }
        requestPreview();
    }
}

void ctrlMapWorkshop::msgComboSelectItem(unsigned id, unsigned)
{
    if(id == Richness || id == Pattern || id == Variation || id == Challenge || id == Clearing || id == Channels
       || id == Scenery || id == Distance)
        requestPreview();
}

void ctrlMapWorkshop::drawImpl()
{
    ctrlGroup::drawImpl();
    if(!GeneratorLayers::isOre(selectedLayer))
        return;

    const DrawPoint origin = getDrawPos() + DrawPoint(397, 510);
    NormalFont->draw(origin - DrawPoint(12, 0), _("Units per node"), FontStyle::RIGHT | FontStyle::VCENTER, COLOR_YELLOW);
    for(unsigned amount = 1; amount <= 7; ++amount)
    {
        const auto pos = origin + DrawPoint((amount - 1) * 46, 0);
        drawRectangle(Rect(pos - DrawPoint(1, 9), Extent(23, 18)), COLOR_BLACK);
        drawRectangle(Rect(pos - DrawPoint(0, 8), Extent(21, 16)), GeneratorLayers::oreColor(selectedLayer, amount));
        NormalFont->draw(pos + DrawPoint(25, 0), std::to_string(amount), FontStyle::VCENTER, COLOR_YELLOW);
    }
}

void ctrlMapWorkshop::selectLayer(unsigned index)
{
    selectedLayer = index;
    preview->setLayer(index);
    getCtrl<ctrlText>(Hint)->setVisible(!GeneratorLayers::isOre(index));
    getCtrl<ctrlText>(Hint)->setText(_(tips[index]));
    for(unsigned i = 0; i < ctrlGeneratorPreview::numLayers; ++i)
    {
        auto* button = getCtrl<ctrlButton>(FirstLayer + i);
        button->setChecked(i == index);
        button->setTexture(i == index ? TextureColor::Green2 : TextureColor::Grey);
    }
    if(current.size())
        showStatus(preview->getSummary());
}

void ctrlMapWorkshop::msgButtonClick(unsigned id)
{
    if(id == Save && current.size())
        save();
    else if(id == Environment)
    {
        const auto landscape = world->get(owner.readSettings().type).s2Id + 1u;
        WINDOWMANAGER.show(std::make_unique<iwEnvironment>(
          landscape, *previewStyle, [this, choice = std::weak_ptr<unsigned>(previewStyle)](unsigned style) {
              if(!choice.expired())
                  setPreviewStyle(style);
          }));
    } else if(id == Reroll)
        getCtrl<ctrlEdit>(Seed)->setText(newSeed());
    else if(id >= FirstLayer && id < FirstLayer + ctrlGeneratorPreview::numLayers)
        selectLayer(id - FirstLayer);
}

void ctrlMapWorkshop::save()
{
    boost::filesystem::path saved;
    try
    {
        saved = rttr::mapGenerator::saveGeneratedMap(RTTRCONFIG.expandPath(s25::folders::mapsOwn), current,
                                                    getCtrl<ctrlEdit>(Name)->getText());
    } catch(const std::exception& e)
    {
        showStatus(e.what(), true);
        return;
    }
    owner.mapSaved(saved);
}
