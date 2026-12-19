#include "GmxResources.hpp"
#include "GmxXml.hpp"

#include "scene/Results.hpp"

namespace openhotline {
namespace {

ResultsArt::Font loadFont(const std::filesystem::path& fonts, std::string_view name) {
  using namespace gmx;
  auto* definition = readXML(resourcePath(fonts, name, ".font.gmx"), @"font");
  ResultsArt::Font font;
  font.texture = fonts / localPath(text(field(definition, @"image")));
  auto* glyphs = [[definition elementsForName:@"glyphs"] firstObject];
  for (NSXMLElement* glyph in [glyphs elementsForName:@"glyph"]) {
    const PixelRect source{number<i32>(attribute(glyph, @"x")), number<i32>(attribute(glyph, @"y")),
                           number<i32>(attribute(glyph, @"w")), number<i32>(attribute(glyph, @"h"))};
    font.glyphs.emplace(number<i32>(attribute(glyph, @"character")),
                        ResultsArt::Glyph{source, number<f32>(attribute(glyph, @"shift")),
                                          number<f32>(attribute(glyph, @"offset"))});
  }
  return font;
}

}

ResultsArt loadResultsArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    ResultsArt art;
    for (const auto* name : {"rmScore", "rmScoreDetails", "rmUnlock", "rmWeaponUnlock"}) {
      art.view = gmx::camera(gmx::readXML(gmx::resourcePath(directory, name, ".room.gmx"), @"room"), SceneView::Camera);
      if (art.view.width != 480 || art.view.height != 270) throw RuntimeError("Unexpected GMX results viewport");
    }
    const auto root = directory.parent_path();
    for (const auto* name : {"fntPointShow", "fntChapter", "fntDate", "fntDetails", "fntFeats", "fntGrade", "fntGrading", "fntUnlock"}) {
      art.fonts.emplace(name, loadFont(root / "fonts", name));
    }
    gmx::Resources resources(root);
    art.palms = resources.animation("sprPalmTrees", 0);
    art.scoreBuildings = resources.animation("sprHouse", 0);
    art.houses = resources.animation("sprHouseSilhouettes", 0);
    art.rasmus = resources.animation("sprMasksBig", 0).at(1);
    art.weapons = resources.animation("sprBigWeapons", 0);
    return art;
  }
}

}
