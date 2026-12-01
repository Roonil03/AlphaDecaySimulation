#pragma once
#include "alpha/core.hpp"
#include <nlohmann/json.hpp>
#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

// Parse into a temporary value so a rejected fit cannot partly change controls.
struct ImportedFitRequest {
  alpha::Request request;
  int potential_model = 0, convention = 0;
  double depth = 100, nuclear_radius = 9, diffuseness = .65, charge_radius = 9;
};

// Inclusive limits; bytes and metadata limits are checked before model validation.
inline constexpr std::size_t fit_max_bytes = 8 * 1024 * 1024;
inline constexpr std::size_t fit_max_cases = 4096;
inline constexpr std::size_t fit_max_calibration_ids = 4096;
inline constexpr std::size_t fit_max_id_bytes = 256;
using FitCancelled = std::function<bool()>;

ImportedFitRequest parse_fit_request(const nlohmann::json &request,
                                    const nlohmann::json &fit,
                                    const FitCancelled &cancelled = {});
struct ValidatedFitImport {
  nlohmann::json fit;
  std::vector<ImportedFitRequest> requests;
};
ValidatedFitImport validate_fit_import(const nlohmann::json &fit,
                                     const FitCancelled &cancelled = {});
ValidatedFitImport read_fit_import(const std::string &path,
                                  const FitCancelled &cancelled = {});
void load_fit_import(nlohmann::json candidate, nlohmann::json &current);

// Only poll() publishes on the UI thread. Failures and cancellation preserve
// the previous valid import, including when a job is ready but not yet polled.
class FitImportJob {
public:
  using Loader = std::function<ValidatedFitImport(const std::string &, const FitCancelled &)>;
  explicit FitImportJob(Loader loader = read_fit_import) : loader_(std::move(loader)) {}
  ~FitImportJob();
  void start(std::string path);
  void cancel();
  bool poll();
  bool running() const { return future_.valid(); }
  const ValidatedFitImport &current() const { return current_; }
  const std::string &error() const { return error_; }
private:
  Loader loader_;
  ValidatedFitImport current_;
  std::shared_ptr<std::atomic_bool> cancelled_;
  std::future<ValidatedFitImport> future_;
  std::string error_;
};
