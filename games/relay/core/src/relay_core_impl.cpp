#include "relay_core_impl.h"
#include "relay_host.h"
#include "delivery_scores.h"
#include "rln_claim.h"

// Every method is gk::Host's (shared by all gamekit games) or the game's own, registered in
// relay_host.cpp; the module only forwards.
struct RelayCorePrivate { std::unique_ptr<gk::Host> host; };

RelayCoreImpl::RelayCoreImpl() : d(new RelayCorePrivate) {
    // The leaderboard: scores travel on this Basecamp's Logos Delivery node; the board and the
    // nickname live in this module's own data.
    d->host = relay::makeHost([this] { return instancePersistencePath(); }, [] { return gk::deliveryTransport("relay_core"); },
                               [] { return std::make_unique<gk::RlnClaim>("relay_core", gk::ClaimTarget::fromEnv("RELAY")); });
}
RelayCoreImpl::~RelayCoreImpl() { delete d; }

std::string RelayCoreImpl::snapshot() { return d->host->snapshot(); }
std::string RelayCoreImpl::newGame(const std::string& optionsJson) { return d->host->newGame(optionsJson); }
std::string RelayCoreImpl::frame(const std::string& gameId, const std::string& inputJson) { return d->host->frame(gameId, inputJson); }
std::string RelayCoreImpl::abandon(const std::string& gameId) { return d->host->abandon(gameId); }
std::string RelayCoreImpl::record(const std::string& gameId) { return d->host->record(gameId); }
std::string RelayCoreImpl::checkRecord(const std::string& seedHex, const std::string& recordJson) { return d->host->checkRecord(seedHex, recordJson); }
std::string RelayCoreImpl::produce_auth(const std::string& requestJson) { return d->host->produceAuth(requestJson); }
std::string RelayCoreImpl::verify_auth(const std::string& requestJson) { return d->host->verifyAuth(requestJson); }
std::string RelayCoreImpl::postScore(const std::string& gameId) { return d->host->postScore(gameId); }
std::string RelayCoreImpl::leaderboard() { return d->host->leaderboard(10); }
std::string RelayCoreImpl::nickname() { return d->host->nickname(); }
std::string RelayCoreImpl::setNickname(const std::string& name) { return d->host->setNickname(name); }
std::string RelayCoreImpl::claim(const std::string& gameId) { return d->host->claim(gameId); }
std::string RelayCoreImpl::claimStatus(const std::string& gameId) { return d->host->claimStatus(gameId); }
