#include "SceneArtLoader.hpp"

#include "HospitalLoader.hpp"
#include "SubwayLoader.hpp"
#include "VanLoader.hpp"

namespace oh::gmx {

std::vector<std::unique_ptr<SceneArtLoader>> sceneArtLoaders() {
  std::vector<std::unique_ptr<SceneArtLoader>> loaders;
  loaders.push_back(std::make_unique<SubwayLoader>());
  loaders.push_back(std::make_unique<HospitalLoader>());
  loaders.push_back(std::make_unique<VanLoader>());
  return loaders;
}

}
