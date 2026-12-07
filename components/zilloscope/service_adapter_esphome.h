#pragma once
// The generic service adapter (PLAN-EXTENSIONS): one Home Assistant action (ESPHome API service) made from a table
// entry (services.h: a name and typed arguments) instead of a typed member function per service, as
// CustomAPIDevice::register_service needs. ESPHome's API takes any UserServiceDescriptor: this one lists the
// arguments from the table and hands the call on as text (ServiceArgs, what the controller's call() takes), so that
// every signature works, today's (none, a string, an int and a string, an int, a string and an int) and any other
// of booleans, integers, floats and strings.
#include <cstdio>
#include <functional>
#include <string>
#include <utility>

#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#include "esphome/core/string_ref.h"

#ifdef USE_API_CUSTOM_SERVICES
#include "esphome/components/api/api_server.h"
#include "esphome/components/api/user_services.h"
#endif

#include "services.h"

namespace esphome::zilloscope_esphome {

#ifdef USE_API_CUSTOM_SERVICES

class ServiceAdapter : public api::UserServiceDescriptor {
 public:
  using Handler = std::function<void(const char *service, const ::zilloscope::ServiceArgs &args)>;

  // `info` must outlive the adapter (the binding keeps the extensions' tables, the core's included).
  ServiceAdapter(const ::zilloscope::ServiceInfo &info, Handler handler)
      : info_(info), handler_(std::move(handler)), key_(fnv1_hash(info.name)) {}

  // Registers it with the API server: listed to Home Assistant at its next connection.
  static void add(const ::zilloscope::ServiceInfo &info, Handler handler) {
    api::global_api_server->register_user_service(new ServiceAdapter(info, std::move(handler)));  // NOLINT: kept
  }

  api::ListEntitiesServicesResponse encode_list_service_response() override {
    api::ListEntitiesServicesResponse msg;
    msg.name = ProgmemStringRef(StringRef(this->info_.name));
    msg.key = this->key_;
    msg.supports_response = api::enums::SUPPORTS_RESPONSE_NONE;
    msg.args.init(this->info_.args.size());
    for (const ::zilloscope::ServiceArg &arg : this->info_.args) {
      auto &listed = msg.args.emplace_back();
      listed.name = ProgmemStringRef(StringRef(arg.name));
      listed.type = type_(arg.type);
    }
    return msg;
  }

  bool execute_service(const api::ExecuteServiceRequest &req) override { return this->execute_(req); }
#ifdef USE_API_USER_DEFINED_ACTION_RESPONSES
  bool execute_service(const api::ExecuteServiceRequest &req, uint32_t /*action_call_id*/) override {
    return this->execute_(req);
  }
#endif

 protected:
  static api::enums::ServiceArgType type_(::zilloscope::ArgType type) {
    switch (type) {
      case ::zilloscope::ArgType::BOOL:
        return api::enums::SERVICE_ARG_TYPE_BOOL;
      case ::zilloscope::ArgType::INT:
        return api::enums::SERVICE_ARG_TYPE_INT;
      case ::zilloscope::ArgType::FLOAT:
        return api::enums::SERVICE_ARG_TYPE_FLOAT;
      case ::zilloscope::ArgType::STRING:
      default:
        return api::enums::SERVICE_ARG_TYPE_STRING;
    }
  }

  // An argument as text, as the controller reads it: the same conversions as ESPHome's get_execute_arg_value.
  static std::string text_(::zilloscope::ArgType type, const api::ExecuteServiceArgument &arg) {
    switch (type) {
      case ::zilloscope::ArgType::BOOL:
        return arg.bool_ ? "true" : "false";
      case ::zilloscope::ArgType::INT:
        return std::to_string(arg.legacy_int != 0 ? arg.legacy_int : arg.int_);
      case ::zilloscope::ArgType::FLOAT: {
        char buffer[24];
        std::snprintf(buffer, sizeof(buffer), "%g", double(arg.float_));
        return buffer;
      }
      case ::zilloscope::ArgType::STRING:
      default:
        return std::string(arg.string_.c_str(), arg.string_.size());
    }
  }

  bool execute_(const api::ExecuteServiceRequest &req) {
    if (req.key != this->key_)
      return false;
    if (req.args.size() != this->info_.args.size())
      return false;
    ::zilloscope::ServiceArgs args;
    for (size_t i = 0; i < this->info_.args.size(); i++)
      args[this->info_.args[i].name] = text_(this->info_.args[i].type, req.args[i]);
    this->handler_(this->info_.name, args);
    return true;
  }

  const ::zilloscope::ServiceInfo &info_;
  Handler handler_;
  uint32_t key_;
};

#endif  // USE_API_CUSTOM_SERVICES

}  // namespace esphome::zilloscope_esphome
