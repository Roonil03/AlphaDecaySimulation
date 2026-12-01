#include "fit_import.hpp"
#include "viewer_request.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

using json = nlohmann::json;

static void require(bool condition, const char *message) {
  if (!condition) throw std::runtime_error(message);
}

static json fixture() {
  return json::parse(R"({
    "schema_version": 1, "dataset_version": "test-v1",
    "preformation": 0.02, "assault_hz": 1e21, "calibration_ids": ["fit"],
    "cases": [{"id": "fit", "split": "calibration", "request": {
      "parent_z": 84, "parent_a": 212, "q_mev": 8.9542, "l": 0, "radius_fm": 9
    }}]
  })");
}

static void rejected_atomically(const json &candidate) {
  json current = fixture();
  const auto before = current;
  bool rejected = false;
  try { load_fit_import(candidate, current); }
  catch (const std::exception &) { rejected = true; }
  require(rejected, "invalid fit accepted");
  require(current == before, "rejected fit changed the current import");
}

static void expect_error(const json &candidate, const std::string &message) {
  try { validate_fit_import(candidate); }
  catch (const std::exception &e) {
    require(std::string(e.what()).find(message) != std::string::npos, "unclear import limit error");
    return;
  }
  throw std::runtime_error("over-limit fit accepted");
}

static void test_limits() {
  auto fit = fixture();
  fit["cases"] = json::array(); fit["calibration_ids"] = json::array();
  for (std::size_t i = 0; i < fit_max_cases; ++i) {
    auto row = fixture()["cases"][0];
    row["id"] = std::to_string(i);
    fit["calibration_ids"].push_back(row["id"]);
    fit["cases"].push_back(std::move(row));
  }
  require(validate_fit_import(fit).requests.size() == fit_max_cases, "inclusive case/ID limit rejected");
  auto too_many = fit;
  too_many["cases"].push_back(fixture()["cases"][0]);
  too_many["cases"][0]["request"] = nullptr;
  expect_error(too_many, "4096 case limit");
  too_many = fit;
  too_many["calibration_ids"].push_back("extra");
  too_many["cases"][0]["request"] = nullptr;
  expect_error(too_many, "4096 calibration ID limit");
  fit = fixture();
  const std::string id(fit_max_id_bytes, 'a');
  fit["calibration_ids"][0] = id; fit["cases"][0]["id"] = id;
  validate_fit_import(fit);
  fit["calibration_ids"][0] = id + 'a';
  expect_error(fit, "256 byte limit");
  fit["calibration_ids"][0] = id; fit["cases"][0]["id"] = id + 'a';
  fit["cases"][0]["request"] = nullptr;
  expect_error(fit, "256 byte limit");

  const auto path = std::filesystem::temp_directory_path() /
      ("alpha-fit-limit-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
  struct Cleanup { std::filesystem::path path; ~Cleanup() { std::filesystem::remove(path); } } cleanup{path};
  auto bytes = fixture().dump();
  bytes.resize(fit_max_bytes, ' ');
  { std::ofstream out(path, std::ios::binary); out << bytes; }
  require(read_fit_import(path.string()).requests.size() == 1, "inclusive byte limit rejected");
  { std::ofstream out(path, std::ios::binary | std::ios::app); out << 'x'; }
  try { read_fit_import(path.string()); throw std::logic_error("over byte limit accepted"); }
  catch (const std::invalid_argument &e) {
    require(std::string(e.what()).find("8 MiB byte limit") != std::string::npos, "unclear byte limit error");
  }
  int checkpoints = 0;
  try { validate_fit_import(fixture(), [&] { return ++checkpoints > 4; }); }
  catch (const std::runtime_error &e) {
    require(std::string(e.what()).find("cancelled") != std::string::npos, "unclear cancellation");
    return;
  }
  throw std::runtime_error("validation ignored cancellation");
}

static void test_mid_model_cancellation() {
  for (const char *kind : {"square_well", "woods_saxon"}) {
    auto fit = fixture();
    auto &request = fit["cases"][0]["request"];
    request["potential_model"] = kind;
    int polls = 0;
    bool stopped = false;
    try { parse_fit_request(request, fit, [&] { return ++polls == 5; }); }
    catch (const std::runtime_error &e) {
      stopped = std::string(e.what()) == "Fit import cancelled";
    }
    require(stopped && polls == 5, "fit cancellation did not stop the radial scan");
  }
}

static void finish(FitImportJob &job) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (job.running() && std::chrono::steady_clock::now() < deadline) {
    job.poll(); std::this_thread::yield();
  }
  require(!job.running(), "background import did not finish");
}

static void test_background_import() {
  auto gate = std::make_shared<std::promise<void>>();
  auto release = gate->get_future().share();
  std::atomic_bool entered = false;
  FitImportJob job([&](const std::string &path, const FitCancelled &cancelled) {
    if (path == "failure") throw std::runtime_error("test import failure");
    if (path == "slow") {
      entered.store(true);
      if (release.wait_for(std::chrono::seconds(5)) != std::future_status::ready)
        throw std::runtime_error("test validation gate timed out");
    }
    return validate_fit_import(fixture(), path == "ready" ? FitCancelled{} : cancelled);
  });
  job.start("good"); finish(job);
  const auto previous = job.current().fit;
  job.start("failure"); finish(job);
  require(job.current().fit == previous && job.error() == "test import failure", "failed import replaced previous data");
  job.start("slow");
  while (!entered.load()) std::this_thread::yield();
  const auto begin = std::chrono::steady_clock::now();
  for (int frame = 0; frame < 200; ++frame)
    require(!job.poll(), "blocked validation unexpectedly finished");
  job.cancel();
  require(std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(250), "UI poll/cancel blocked on validation");
  require(job.current().fit == previous, "in-flight cancellation replaced previous data");
  gate->set_value(); finish(job);
  require(job.current().fit == previous && job.error() == "Fit import cancelled", "cancelled import replaced previous data");
  job.start("ready"); job.cancel(); finish(job);
  require(job.current().fit == previous && job.error() == "Fit import cancelled", "completed cancellation was published");
  job.start("good"); finish(job);
  require(job.error().empty(), "successful retry retained import error");
}

static void test_catalog_after_import() {
  auto fit = fixture();
  auto request = parse_fit_request(fit["cases"][0]["request"], fit).request;
  require(!request.research_model, "fixture must cover omitted research_model");
  apply_catalog_request(json{{"z", 84}, {"a", 212}, {"q_mev", 8.9542},
                             {"parent_binding_mev", 1655.7716856}}, request);
  const auto result = alpha::calculate(request);
  require(result.research_log10_half_life_s.has_value() && result.shell_log10_half_life_s.has_value(),
          "catalog selection after import lost Qi or Ren comparison");
}

int main(int argc, char **argv) {
  try {
    if (argc == 2) { read_fit_import(argv[1]); return 0; }
    test_limits();
    test_background_import();
    test_mid_model_cancellation();
    test_catalog_after_import();
    json current;
    load_fit_import(fixture(), current);
    const auto imported = parse_fit_request(current["cases"][0]["request"], current);
    require(imported.request.parent_z == 84 && imported.request.preformation == .02,
            "valid fit request changed");
    for (const char *key : {"schema_version", "parent_z", "parent_a", "l"}) {
      for (const auto &value : {json(1.0), json(true), json("1"), json(nullptr),
                                json(2147483648ULL), json(-2147483649LL)}) {
        auto candidate = fixture();
        candidate["cases"][0]["request"][key] = value;
        rejected_atomically(candidate);
      }
    }
    for (const auto &value : {json(1.0), json(true), json(2), json(nullptr)}) {
      auto candidate = fixture();
      candidate["schema_version"] = value;
      rejected_atomically(candidate);
    }
    for (const char *key : {"parent_z", "parent_a", "l", "q_mev", "radius_fm"}) {
      auto candidate = fixture();
      candidate["cases"][0]["request"].erase(key);
      rejected_atomically(candidate);
    }
    for (const auto &change : {json{{"schema_version", 2}}, json{{"parent_z", 2}}, json{{"l", -1}},
                              json{{"q_mev", "9"}}, json{{"radius_fm", false}},
                              json{{"channels", json::array()}},
                              json{{"potential_model", "unsupported"}},
                              json{{"potential_model", "square_well"}, {"nuclear_depth_mev", -1}}}) {
      auto candidate = fixture();
      candidate["cases"][0]["request"].update(change);
      rejected_atomically(candidate);
    }
    for (const auto &change : {json{{"cases", nullptr}}, json{{"calibration_ids", {"absent"}}},
                              json{{"preformation", true}}, json{{"preformation", 0}},
                              json{{"assault_hz", std::numeric_limits<double>::infinity()}},
                              json{{"dataset_version", "  "}}}) {
      auto candidate = fixture();
      candidate.update(change);
      rejected_atomically(candidate);
    }
    // Every row is checked before replacing a previously valid import.
    auto candidate = fixture();
    auto bad = candidate["cases"][0];
    bad["id"] = "bad"; bad["split"] = "validation";
    bad["request"]["parent_a"] = 212.5;
    candidate["cases"].push_back(bad);
    rejected_atomically(candidate);
    for (const char *kind : {"square_well", "woods_saxon"}) {
      auto valid = fixture();
      auto &request = valid["cases"][0]["request"];
      request.update({{"schema_version", 1}, {"potential_model", kind},
                      {"centrifugal_convention", "langer_wkb"}, {"nuclear_depth_mev", 100},
                      {"research_model", true}, {"parent_binding_mev", nullptr}});
      load_fit_import(valid, current);
      require(parse_fit_request(request, valid).convention == 1, "valid convention lost");
    }
    std::cout << "fit import limits, background cancellation, catalog comparisons and atomic validation passed\n";
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
