#ifndef __interface_impl_cpp__
#define __interface_impl_cpp__

#include "interface_impl.hpp"
#include "../../single_include/nlohmann/json.hpp"
#include "tcp_server.hpp"
#include "tw/tnmi_dialout.pb.h"
#include <google/protobuf/any.pb.h>
#include <iomanip>
#include <sstream>
#include <zlib.h>

int app::handle_event(const short event) {
  std::cout << "fn:" << __func__ << ":" << __LINE__ << " events:" << event
            << std::endl;
  get_http2_handler().handle_event(event);
}

int app::handle_read(std::int32_t handle, const std::string &in) {
  // feed to nghttp2 layer to decode request per HTTP2 protocol
  std::string rsp, path;
  get_http2_handler().main(handle, in, rsp, path);

  if (!rsp.empty() && rsp.length() > 5) {

    if (path.length() > 0 && (!path.compare("Subscribe"))) {
      // This Subscribe path can be either gNMI SubscribeRequest or
      // tnmi::DeviceResponse (bidi stream). Try DeviceResponse first (it
      // carries google.protobuf.Any with diag payloads).
      auto maybe_gzip_decode = [](const std::string &in,
                                  std::string &out) -> bool {
        // GZIP magic header 0x1f 0x8b
        if (in.size() < 2 || static_cast<unsigned char>(in[0]) != 0x1f ||
            static_cast<unsigned char>(in[1]) != 0x8b) {
          out = in;
          return true; // not gzip, passthrough
        }
        z_stream strm;
        memset(&strm, 0, sizeof(strm));
        // 16 + MAX_WBITS enables gzip decoding with automatic header detection
        if (inflateInit2(&strm, 16 + MAX_WBITS) != Z_OK) {
          return false;
        }
        std::string result;
        result.reserve(in.size() * 2);
        strm.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.data()));
        strm.avail_in = static_cast<uInt>(in.size());
        int ret = Z_OK;
        do {
          char buffer[8192];
          strm.next_out = reinterpret_cast<Bytef *>(buffer);
          strm.avail_out = sizeof(buffer);
          ret = inflate(&strm, Z_NO_FLUSH);
          if (ret != Z_OK && ret != Z_STREAM_END) {
            inflateEnd(&strm);
            return false;
          }
          size_t produced = sizeof(buffer) - strm.avail_out;
          if (produced)
            result.append(buffer, produced);
        } while (ret != Z_STREAM_END);
        inflateEnd(&strm);
        out.swap(result);
        return true;
      };

      std::string payload;
      if (!maybe_gzip_decode(rsp, payload)) {
        std::cout << "fn:" << __func__ << ":" << __LINE__
                  << " Failed to decompress gzip payload length:"
                  << rsp.length() << std::endl;
        payload = rsp; // fallback to original bytes
      }

      std::cout << "fn:" << __func__ << ":" << __LINE__
                << " DeviceResponse received length:" << payload.length()
                << std::endl;
      tnmi::DeviceResponse dev_resp;
      if (dev_resp.ParseFromString(payload)) {
        std::cout << "fn:" << __func__ << ":" << __LINE__
                  << " DeviceResponse parsed successfully" << std::endl;
        auto to_json = [](const google::protobuf::Message &message) {
          std::string json_output;
          google::protobuf::util::JsonPrintOptions options;
          options.add_whitespace = true;
          options.preserve_proto_field_names = true;
          google::protobuf::util::MessageToJsonString(message, &json_output,
                                                      options);
          std::cerr << "--- Message as JSON ---" << std::endl;
          std::cerr << json_output << std::endl;
          std::cerr << "-----------------------" << std::endl;
        };

        // Print the envelope
        to_json(dev_resp);

        // Unpack known diag responses from Any
        const auto &any = dev_resp.response();
        // Try a set of expected diagnostic response types
        tnoi::diag::StartDownlinkConnectionsTestResponse sd_resp;
        tnoi::diag::StartRoundTripConnectionsTestResponse srt_resp;
        tnoi::diag::StartMgmtPlaneTestResponse sm_resp;
        tnoi::diag::StopDownlinkConnectionsTestResponse stop_dl_resp;
        tnoi::diag::StopRoundTripConnectionsTestResponse stop_rt_resp;
        tnoi::diag::StopMgmtPlaneTestResponse stop_mgmt_resp;
        tnoi::diag::GetDownlinkConnectionsTestResultResponse gdl_resp;
        tnoi::diag::GetRoundTripConnectionsTestResultResponse grt_resp;
        tnoi::diag::GetMgmtPlaneTestResultResponse gmgmt_resp;
        tnoi::diag::StartBackhaulTrafficTestResponse sbh_resp;
        tnoi::diag::StopBackhaulTrafficTestResponse stbh_resp;
        tnoi::diag::GetBackhaulTrafficTestResultResponse gbh_resp;
        tnoi::diag::StartCableTestResponse sc_resp;
        tnoi::diag::GetCableTestResultResponse gc_resp;
        tnoi::diag::StartSpectrumScanResponse sss_resp;
        tnoi::diag::StopSpectrumScanResponse sps_resp;
        tnoi::diag::GetSpectrumScanResultResponse gss_resp;
        tnoi::diag::NetworkEntryHistoryResponse neh_resp;

        // Also support diagnostic request messages carried in Any
        tnoi::diag::StartDownlinkConnectionsTestRequest sd_req;
        tnoi::diag::StartRoundTripConnectionsTestRequest srt_req;
        tnoi::diag::StartMgmtPlaneTestRequest sm_req;
        tnoi::diag::StopDownlinkConnectionsTestRequest stop_dl_req;
        tnoi::diag::StopRoundTripConnectionsTestRequest stop_rt_req;
        tnoi::diag::StopMgmtPlaneTestRequest stop_mgmt_req;
        tnoi::diag::GetDownlinkConnectionsTestResultRequest gdl_req;
        tnoi::diag::GetRoundTripConnectionsTestResultRequest grt_req;
        tnoi::diag::GetMgmtPlaneTestResultRequest gmgmt_req;
        tnoi::diag::StartBackhaulTrafficTestRequest sbh_req;
        tnoi::diag::StopBackhaulTrafficTestRequest stbh_req;
        tnoi::diag::GetBackhaulTrafficTestResultRequest gbh_req;
        tnoi::diag::StartCableTestRequest sc_req;
        tnoi::diag::GetCableTestResultRequest gc_req;
        tnoi::diag::StartSpectrumScanRequest sss_req;
        tnoi::diag::StopSpectrumScanRequest sps_req;
        tnoi::diag::GetSpectrumScanResultRequest gss_req;
        tnoi::diag::NetworkEntryHistoryRequest neh_req;

        bool unpacked = false;
#define TRY_UNPACK(typevar)                                                    \
  if (!unpacked && any.UnpackTo(&typevar)) {                                   \
    to_json(typevar);                                                          \
    unpacked = true;                                                           \
  }
        // Try request types first
        TRY_UNPACK(sd_req)
        TRY_UNPACK(srt_req)
        TRY_UNPACK(sm_req)
        TRY_UNPACK(stop_dl_req)
        TRY_UNPACK(stop_rt_req)
        TRY_UNPACK(stop_mgmt_req)
        TRY_UNPACK(gdl_req)
        TRY_UNPACK(grt_req)
        TRY_UNPACK(gmgmt_req)
        TRY_UNPACK(sbh_req)
        TRY_UNPACK(stbh_req)
        TRY_UNPACK(gbh_req)
        TRY_UNPACK(sc_req)
        TRY_UNPACK(gc_req)
        TRY_UNPACK(sss_req)
        TRY_UNPACK(sps_req)
        TRY_UNPACK(gss_req)
        TRY_UNPACK(neh_req)
        // Then response types
        TRY_UNPACK(sd_resp)
        TRY_UNPACK(srt_resp)
        TRY_UNPACK(sm_resp)
        TRY_UNPACK(stop_dl_resp)
        TRY_UNPACK(stop_rt_resp)
        TRY_UNPACK(stop_mgmt_resp)
        TRY_UNPACK(gdl_resp)
        TRY_UNPACK(grt_resp)
        TRY_UNPACK(gmgmt_resp)
        TRY_UNPACK(sbh_resp)
        TRY_UNPACK(stbh_resp)
        TRY_UNPACK(gbh_resp)
        TRY_UNPACK(sc_resp)
        TRY_UNPACK(gc_resp)
        TRY_UNPACK(sss_resp)
        TRY_UNPACK(sps_resp)
        TRY_UNPACK(gss_resp)
        TRY_UNPACK(neh_resp)
#undef TRY_UNPACK

        if (!unpacked) {
          std::cerr << "Subscribe Any type_url:" << any.type_url()
                    << " could not be unpacked to known diag types"
                    << std::endl;
        }
      } else {
        std::cout << "fn:" << __func__ << ":" << __LINE__
                  << " Parsing error received length:" << payload.length()
                  << std::endl;

        auto len = payload.length();
        for (auto i = 0; i < len; i++) {
          if (i % 16 == 0) {
            printf("\n");
          }
          printf("%02x ", (unsigned char)payload[i]);
        }
        printf("\n");
        // Try gNMI SubscribeRequest as a fallback
        gnmi::SubscribeRequest req;
        if (!req.ParseFromString(payload)) {
          std::cout << "fn:" << __func__ << ":" << __LINE__
                    << " Also failed to parse gNMI SubscribeRequest length:"
                    << payload.length() << std::endl;
          return false;
        }
        DebugString(payload, &req);
        if (req.request_case() == gnmi::SubscribeRequest::kSubscribe) {
          std::cout << "fn:" << __func__ << ":" << __LINE__
                    << " gnmi::SubscribeRequest::kSubscribe" << std::endl;
        }
        if (req.request_case() == gnmi::SubscribeRequest::kPoll) {
          std::cout << "fn:" << __func__ << ":" << __LINE__
                    << " gnmi::SubscribeRequest::kPoll" << std::endl;
        }
      }
    } else if (path.length() > 0 &&
               (!path.compare("PushSubscriptionUpdates"))) {
      // Decompress gzip if present before parsing gNMI SubscribeResponse
      auto maybe_gzip_decode = [](const std::string &in,
                                  std::string &out) -> bool {
        if (in.size() < 2 || static_cast<unsigned char>(in[0]) != 0x1f ||
            static_cast<unsigned char>(in[1]) != 0x8b) {
          out = in;
          return true; // not gzip, passthrough
        }
        z_stream strm;
        memset(&strm, 0, sizeof(strm));
        if (inflateInit2(&strm, 16 + MAX_WBITS) != Z_OK) {
          return false;
        }
        std::string result;
        result.reserve(in.size() * 2);
        strm.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.data()));
        strm.avail_in = static_cast<uInt>(in.size());
        int ret = Z_OK;
        do {
          char buffer[8192];
          strm.next_out = reinterpret_cast<Bytef *>(buffer);
          strm.avail_out = sizeof(buffer);
          ret = inflate(&strm, Z_NO_FLUSH);
          if (ret != Z_OK && ret != Z_STREAM_END) {
            inflateEnd(&strm);
            return false;
          }
          size_t produced = sizeof(buffer) - strm.avail_out;
          if (produced)
            result.append(buffer, produced);
        } while (ret != Z_STREAM_END);
        inflateEnd(&strm);
        out.swap(result);
        return true;
      };

      std::string payload;
      if (!maybe_gzip_decode(rsp, payload)) {
        std::cout << "fn:" << __func__ << ":" << __LINE__
                  << " Failed to decompress gzip payload length:"
                  << rsp.length() << std::endl;
        payload = rsp;
      }

      gnmi::SubscribeResponse sub_resp;
      auto dbg_out = [&sub_resp, this,
                      func = __func__](const std::string &data) -> bool {
        if (!sub_resp.ParseFromString(data)) {
          // get_http2_handler().clear_app_data();
          std::cout << "fn:" << func << ":" << __LINE__
                    << " Failed to parse message of type: "
                    << gnmi::SubscribeResponse::descriptor()->full_name()
                    << " length:" << data.length() << std::endl;
#if 0
          auto len = data.length();
          for(auto i = 0; i < len; i++) {
            if(i % 16 == 0) {
              printf("\n");
            }
            printf("%02x ", (unsigned char)data[i]);
          }
          printf("\n");
#endif
          return false;
        }
        std::cout << "fn:" << func << ":" << __LINE__
                  << " Parsed message of type: "
                  << gnmi::SubscribeResponse::descriptor()->full_name()
                  << " length:" << data.length() << " Publishing to MQTT Broker"
                  << std::endl;
        std::string json_output;
        google::protobuf::util::JsonPrintOptions options;
        options.add_whitespace = true;
        options.preserve_proto_field_names = true;

        google::protobuf::util::MessageToJsonString(sub_resp, &json_output,
                                                    options);
        // nlohmann::json json_obj = nlohmann::json::parse(json_output);
        // std::cout << "fn:" << func << ":" << __LINE__ << " json_obj size:" <<
        // json_obj.dump().length() << std::endl; std::cout << "fn:" << func <<
        // ":" << __LINE__ << " json_obj :" << json_obj.dump() << std::endl;
        // std::cerr << json_output.length() << std::endl;
        // std::cerr << json_output << std::endl;
        std::cerr << "--- Message as JSON ---" << std::endl;
        std::cerr << json_output << std::endl;
        std::cerr << "-----------------------" << std::endl;

        std::string command =
            "/app/mosquitto_pub -h 0.0.0.0 -p 1883 -t "
            "device_id/s147f2223907369 -i tw_publisher -m \"" +
            std::to_string(json_output.length()) + "\n" + json_output + "\"";
        std::cerr << command << std::endl;
        system(command.c_str());
        get_http2_handler().clear_app_data();
        return true;
      };
      dbg_out(payload);
    } else if (path.length() > 0 && (!path.compare("IsAlive"))) {
      gnmi::Empty empty;
      DebugString(rsp, &empty);
    }
  }
  return 0;
}

void app::handle_new_connection(const int &handle, const std::string &addr) {
  m_handle = handle;
  m_addr = addr;
  get_http2_handler().handle_new_connection(handle, addr);
}

void app::handle_connection_close(int handle) {
  get_http2_handler().handle_connection_close(handle);
}

#endif
