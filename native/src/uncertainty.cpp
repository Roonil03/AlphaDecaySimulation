#include "alpha/uncertainty.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <limits>
#include <vector>
namespace alpha {
namespace {
UncertaintyResult distribution_factor(const UncertaintyRequest& r, std::array<double,16>& L) {
    UncertaintyResult out;
    if (r.draws == 0 || r.draws > 1000000) { out.status="invalid"; out.message="Draw count must be between 1 and 1000000"; return out; }
    std::array<double,16> cov{};
    if (r.covariance) cov=*r.covariance;
    else { out.assumed_independent=true; for (int i=0;i<4;++i) { if (!std::isfinite(r.standard_deviations[i]) || r.standard_deviations[i]<0) {out.status="invalid"; out.message="Invalid standard deviation"; return out;} cov[4*i+i]=r.standard_deviations[i]*r.standard_deviations[i]; } }
    for (double x:cov) if (!std::isfinite(x)) {out.status="invalid"; out.message="Covariance must be finite"; return out;}
    // Factor in dimensionless correlation coordinates so a large variance in
    // one parameter cannot hide an invalid covariance on a smaller-scale axis.
    std::array<double,4> sigma{};
    for (int i=0;i<4;++i) {
        if (cov[4*i+i]<0) {out.status="invalid"; out.message="Covariance has a negative variance"; return out;}
        sigma[i]=std::sqrt(cov[4*i+i]);
    }
    std::array<double,16> correlation{};
    const double tolerance=64*std::numeric_limits<double>::epsilon();
    for (int i=0;i<4;++i) for (int j=0;j<4;++j) {
        if (sigma[i]==0 || sigma[j]==0) {
            if (cov[4*i+j]!=0) {out.status="invalid"; out.message="Zero variance requires zero covariance"; return out;}
        } else {
            correlation[4*i+j]=(cov[4*i+j]/sigma[i])/sigma[j];
            if (!std::isfinite(correlation[4*i+j]) || std::abs(correlation[4*i+j])>1+tolerance) {out.status="invalid"; out.message="Covariance is not positive semidefinite"; return out;}
        }
    }
    for (int i=0;i<4;++i) for (int j=0;j<4;++j) if (std::abs(correlation[4*i+j]-correlation[4*j+i])>tolerance) {out.status="invalid"; out.message="Covariance must be symmetric"; return out;}
    for (int i=0;i<4;++i) for (int j=0;j<=i;++j) {
        double x=correlation[4*i+j]; for(int k=0;k<j;++k) x-=L[4*i+k]*L[4*j+k];
        if (i==j) {if (x < -tolerance) {out.status="invalid"; out.message="Covariance is not positive semidefinite"; return out;} L[4*i+j]=std::sqrt(std::max(0.0,x));}
        else if (L[4*j+j]>0) L[4*i+j]=x/L[4*j+j];
        else if (std::abs(x)>tolerance) {out.status="invalid"; out.message="Covariance is not positive semidefinite"; return out;}
    }
    for (int i=0;i<4;++i) for (int j=0;j<=i;++j) L[4*i+j]*=sigma[i];
    return out;
}
}
std::optional<std::string> validate_uncertainty_request(const UncertaintyRequest& r) {
    std::array<double,16> L{};
    const auto validation=distribution_factor(r,L);
    if (validation.status=="invalid") return validation.message;
    return std::nullopt;
}
UncertaintyResult sample_spherical_uncertainty(const UncertaintyRequest& r, const std::function<bool()>& cancelled) {
    std::array<double,16> L{};
    auto out=distribution_factor(r,L);
    if (out.status=="invalid") return out;
    std::mt19937_64 rng(r.seed); std::normal_distribution<double> normal; std::vector<double> values; values.reserve(r.draws);
    for (std::size_t n=0;n<r.draws;++n) {
        if (cancelled && cancelled()) {out.status="cancelled"; out.message="Cancelled"; return out;}
        std::array<double,4> z{}, d{}; for (auto& v:z) v=normal(rng);
        for (int i=0;i<4;++i) for (int j=0;j<=i;++j) d[i]+=L[4*i+j]*z[j];
        auto p=r.baseline; p.q_mev+=d[0]; p.potential.nuclear_depth_mev+=d[1]; p.potential.nuclear_radius_fm+=d[2]; p.potential.diffuseness_fm+=d[3];
        if (p.q_mev<=0) {++out.closed; ++out.rejected; continue;}
        auto x=calculate_spherical_wkb(p, cancelled);
        if(x.status=="cancelled") {out.status="cancelled"; out.message="Cancelled"; return out;}
        if(x.status=="ok" && x.log10_half_life_s && std::isfinite(*x.log10_half_life_s)) values.push_back(*x.log10_half_life_s);
        else {++out.rejected; if(x.status=="closed_barrier") ++out.closed; else if(x.status=="zero_preformation") ++out.zero_rate; else if(x.status=="invalid_input") ++out.invalid; else if(x.status=="numerical_error") ++out.numerical_failure; else ++out.unsupported;}
    }
    out.accepted=values.size(); out.rejection_fraction=static_cast<double>(out.rejected)/r.draws; if(values.empty()) {out.status="no_valid_draws"; out.message="All parameter draws were rejected"; return out;}
    std::sort(values.begin(),values.end()); auto quantile=[&](double q) {double pos=q*(values.size()-1); auto lo=static_cast<std::size_t>(pos); auto hi=std::min(lo+1,values.size()-1); return values[lo]+(pos-lo)*(values[hi]-values[lo]);};
    out.log10_half_life_p16=quantile(.16); out.log10_half_life_p50=quantile(.5); out.log10_half_life_p84=quantile(.84); out.status="ok";
    out.message=out.assumed_independent ? "Quantiles conditional on retained finite-rate draws; covariance absent, parameters assumed independent; model and numerical errors are separate" : "Quantiles conditional on retained finite-rate draws; model and numerical errors are separate"; return out;
}
}



