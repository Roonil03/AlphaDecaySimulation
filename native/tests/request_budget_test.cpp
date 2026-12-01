#include "request_budget.hpp"
#include "numerical_analysis.hpp"
#include "channel_json.hpp"
#include "alpha/deformation.hpp"
#include "alpha/uncertainty.hpp"
#include <sstream>

void check(bool value) { if(!value) throw std::runtime_error("request budget regression"); }
template<class F> void exceeds(F f, const char* category) {
    bool rejected=false;
    try { f(); } catch(const std::invalid_argument& e) {
        rejected=std::string(e.what())==std::string("request budget exceeded: ")+category;
    }
    check(rejected);
}
int main() {
    std::istringstream at(std::string(RequestBudget::max_input_bytes,' '));
    check(RequestBudget::read_input(at).size()==RequestBudget::max_input_bytes);
    std::istringstream over(std::string(RequestBudget::max_input_bytes+1,' '));
    exceeds([&]{RequestBudget::read_input(over);},"input bytes");
    RequestBudget::channels(RequestBudget::max_channels);
    exceeds([]{RequestBudget::channels(RequestBudget::max_channels+1);},"channel count");
    RequestBudget samples;
    samples.samples(RequestBudget::max_samples/2);
    samples.samples(RequestBudget::max_samples/2);
    exceeds([&]{samples.samples(1);},"samples");
    RequestBudget retained;
    retained.retain(RequestBudget::max_result_bytes/2);
    retained.retain(RequestBudget::max_result_bytes/2);
    exceeds([&]{retained.retain(1);},"retained results");
    RequestBudget work;
    work.work(RequestBudget::max_work/2);
    work.work(RequestBudget::max_work/2);
    check(!work.cancelled(0));
    check(work.cancelled());
    exceeds([&]{work.check();},"numerical work");
    RequestBudget expired(RequestBudget::Clock::now());
    check(expired.cancelled(0));
    exceeds([&]{expired.check();},"deadline");

    // A deadline must reach the inner radial scan, not just the channel loop.
    alpha::SphericalWkbRequest input;
    int polls=0;
    check(alpha::calculate_spherical_wkb(input,[&]{return ++polls==5;}).status=="cancelled");
    check(polls==5);
    polls=0;
    alpha::UncertaintyRequest u; u.baseline=input;
    check(alpha::sample_spherical_uncertainty(u,[&]{return ++polls==5;}).status=="cancelled");
    polls=0;
    check(alpha::calculate_deformed_wkb(input,{0,0},[&]{return ++polls==5;}).status=="cancelled");
    polls=0;
    check(alpha::calculate_deformed_wkb(input,{.1,0},[&]{return ++polls==5;}).status=="cancelled");
    RequestBudget exhausted;
    exhausted.work(RequestBudget::max_work);
    exceeds([&]{run_channels({{"channels",nlohmann::json::array({{{"l",0}}})}},input,[&]{return exhausted.cancelled();},&exhausted);},"numerical work");
}
