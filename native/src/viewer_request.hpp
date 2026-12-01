#pragma once
#include "alpha/core.hpp"
#include <nlohmann/json.hpp>

// Catalog identity includes comparison eligibility, independent of previously
// imported controls. Preserve user-adjustable boundary and rate parameters.
inline void apply_catalog_request(const nlohmann::json &entry, alpha::Request &request) {
  request.parent_z = entry.at("z");
  request.parent_a = entry.at("a");
  request.q_mev = entry.at("q_mev");
  request.l = entry.value("l", 0);
  request.research_model = alpha::Request{}.research_model;
  request.parent_binding_mev = entry.contains("parent_binding_mev") && !entry.at("parent_binding_mev").is_null()
      ? std::optional<double>{entry.at("parent_binding_mev").get<double>()} : std::nullopt;
}
