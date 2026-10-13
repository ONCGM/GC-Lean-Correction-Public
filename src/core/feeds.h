#pragma once
#include "correction.h"
namespace lean::detail {
bool feeds_enabled(const Settings&);
Result with_feeds(const Source&,const Settings&,std::stop_token);
void validate_feeds(const Source&,const Result&,std::stop_token);
}
