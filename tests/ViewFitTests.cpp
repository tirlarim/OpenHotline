#include "TestSupport.hpp"
#include "scene/ViewFit.hpp"

namespace openhotline::test {
namespace {

constexpr PixelRect view{0, 0, 480, 270};

TEST(ViewFitTest, GameFillsEveryWindowShape) {
  for (const glm::dvec2 window : {glm::dvec2(1440, 810), glm::dvec2(1852, 1052), glm::dvec2(3456, 2234),
                                  glm::dvec2(900, 1400), glm::dvec2(301, 222)}) {
    const auto fit = fitView(window, view, ViewMode::Fill);
    EXPECT_NEAR(fit.origin.x, 0, 0.001);
    EXPECT_NEAR(fit.origin.y, 0, 0.001);
    EXPECT_NEAR(fit.size.x, window.x, 0.001);
    EXPECT_NEAR(fit.size.y, window.y, 0.001);
    EXPECT_GE(fit.view.x, 479.99F);
    EXPECT_GE(fit.view.y, 269.99F);
    EXPECT_NEAR(static_cast<f64>(fit.view.x) / static_cast<f64>(fit.view.y), window.x / window.y, 0.001) << "Pixels must stay square";
  }
}

TEST(ViewFitTest, MatchingShapeShowsExactlyTheGmxView) {
  const auto fit = fitView({1851, 1041.1875}, view, ViewMode::Fill);
  EXPECT_NEAR(fit.view.x, 480, 0.01F);
  EXPECT_NEAR(fit.view.y, 270, 0.01F);
}

TEST(ViewFitTest, ResultsExtendSidewaysAndStaticScenesStayWhole) {
  const auto wide = fitView({2000, 800}, view, ViewMode::ExtendWidth);
  EXPECT_NEAR(wide.size.x, 2000, 0.001);
  EXPECT_NEAR(wide.view.y, 270, 0.01F);
  const auto tall = fitView({960, 1000}, view, ViewMode::ExtendWidth);
  EXPECT_NEAR(tall.size.x, 960, 0.001);
  EXPECT_NEAR(tall.origin.y, 230, 0.001);
  const auto whole = fitView({2000, 800}, view, ViewMode::Contain);
  EXPECT_NEAR(whole.size.y, 800, 0.001);
  EXPECT_NEAR(whole.view.x, 480, 0.01F);
}

}
}
