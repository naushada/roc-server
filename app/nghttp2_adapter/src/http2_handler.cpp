#include <iostream>
#ifndef __http2_handler_cpp__
#define __http2_handler_cpp__

#include "http2_handler.hpp"
#include <arpa/inet.h>
#include <cstdint>
#include <google/protobuf/empty.pb.h>
#include <sstream>
#include <unistd.h>
#include <vector>

http2_handler::stream_data *
http2_handler::get_stream_data(std::int32_t stream_id) {
  auto it = m_stream_data_map.find(stream_id);
  if (it != m_stream_data_map.end()) {
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << "
    // stream_data found for stream_id:" << stream_id << std::endl;
    return it->second.get();
  } else {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " stream_data not found for stream_id:" << stream_id
              << std::endl;
    return nullptr;
  }
}

void http2_handler::add_stream_data(
    std::int32_t stream_id, std::unique_ptr<stream_data> stream_data_p) {
  auto [it, success] =
      m_stream_data_map.emplace(stream_id, std::move(stream_data_p));
  if (!success) {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " Fatal error: stream_data already exists for stream_id:"
              << stream_id << std::endl;
    return;
  }
  // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << "
  // stream_data added for stream_id:" << stream_id << std::endl;
}

void http2_handler::delete_stream_data(std::int32_t stream_id) {
  auto it = m_stream_data_map.find(stream_id);
  if (it != m_stream_data_map.end()) {
    m_stream_data_map.erase(it);
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << "
    // stream_data deleted for stream_id:" << stream_id << std::endl;
  } else {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " Fatal error: stream_data not found for stream_id:"
              << stream_id << std::endl;
  }
}

bool http2_handler::is_stream_data_found(std::int32_t stream_id) {
  auto it = m_stream_data_map.find(stream_id);
  if (it != m_stream_data_map.end()) {
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << "
    // stream_data found for stream_id:" << stream_id << std::endl;
    return true;
  } else {
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << "
    // stream_data not found for stream_id:" << stream_id << std::endl;
    return false;
  }
  return true;
}

std::int32_t http2_handler::build_end_headers_frame(std::int32_t stream_id) {
  nghttp2_nv trailers[] = {MAKE_NV("grpc-status", "0"),
                           MAKE_NV("grpc-message", "OK")};
  // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " submitting
  // end headers frame to nghttp2 library" << std::endl;
  auto rv =
      nghttp2_submit_headers(m_ctx_p.get(), NGHTTP2_FLAG_END_STREAM, stream_id,
                             nullptr, trailers, ARRLEN(trailers), this);
  if (rv != 0) {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " Fatal error:" << nghttp2_strerror(rv) << std::endl;
    return -1;
  }
  return rv;
}

std::int32_t http2_handler::build_end_stream_frame(std::int32_t stream_id) {
  return 0;
}

std::string http2_handler::build_empty_data_frame() {
  google::protobuf::Empty empty_msg;
  std::string payload_bytes;
  empty_msg.SerializeToString(&payload_bytes);
  std::stringstream ss;
  bool is_compressed = false;
  ss.write(reinterpret_cast<const char *>(&is_compressed),
           sizeof(is_compressed));
  std::uint32_t message_length = payload_bytes.size();
  if (message_length > 0) {
    std::uint32_t message_length_be = htonl(message_length);
    ss.write(reinterpret_cast<const char *>(&message_length_be),
             sizeof(message_length_be));
  } else {
    std::uint32_t message_length_be = 0;
    ss.write(reinterpret_cast<const char *>(&message_length_be),
             sizeof(message_length_be));
  }

  ss.write(payload_bytes.data(), payload_bytes.size());
  std::string grpc_header_bytes = ss.str();
  auto stream_data_p = get_stream_data(get_current_stream_id());
  if (stream_data_p == nullptr) {
    return std::string();
  }
  stream_data_p->rsp_data(grpc_header_bytes);
  return grpc_header_bytes;
}

std::int32_t http2_handler::build_headers_frame(std::int32_t stream_id) {
  nghttp2_nv resp_headers[] = {
    MAKE_NV(":status", "200"), MAKE_NV("content-type", "application/grpc"),
    MAKE_NV("grpc-encoding", "identity"),
    // MAKE_NV("content-length",
    // std::to_string(get_stream_data().rsp_data().length()).c_str()),
    MAKE_NV("grpc-accept-encoding", "identity,deflate,gzip")
    // MAKE_NV("grpc-accept-encoding", "identity")};

    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << "
    // submitting start headers frame to nghttp2 library" << std::endl;
    auto rv = nghttp2_submit_headers(m_ctx_p.get(), NGHTTP2_FLAG_NONE,
                                     stream_id, nullptr, resp_headers,
                                     ARRLEN(resp_headers), this);
  if (rv != 0) {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " Fatal error: " << nghttp2_strerror(rv) << std::endl;
    return -1;
  }
  return 0;
}

std::int32_t http2_handler::respond_grpc_ok(std::int32_t stream_id) {
  // Minimal gRPC OK with headers + (Empty proto) message + trailers
  nghttp2_data_provider data_prd;
  data_prd.source.ptr = nullptr;
  data_prd.read_callback = data_read_once_cb;
  // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " submitting
  // empty data frame to the peer" << std::endl;
  int rv = nghttp2_submit_data(m_ctx_p.get(), NGHTTP2_FLAG_NONE, stream_id,
                               &data_prd);
  if (rv != 0) {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " Fatal error: " << nghttp2_strerror(rv) << std::endl;
    return -1;
  }

  return 0;
}

ssize_t http2_handler::data_read_once_cb(nghttp2_session *session,
                                         int32_t stream_id, uint8_t *buf,
                                         size_t length, uint32_t *data_flags,
                                         nghttp2_data_source *source,
                                         void *user_data) {
  (void)source;
  auto *ctx_p = static_cast<http2_handler *>(user_data);
  (void)session;
  (void)stream_id;
  auto rsp_data = ctx_p->build_empty_data_frame();
  if (rsp_data.length() <= length) {
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " copying
    // data to buffer length:" << length << std::endl;
    memcpy(buf, rsp_data.data(), rsp_data.length());
    *data_flags |= NGHTTP2_DATA_FLAG_EOF;
    return rsp_data.length();
  } else {
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " Fatal
    // error: rsp_data.length() > length" << std::endl;
    return rsp_data.length() | NGHTTP2_ERR_EOF;
  }
}

int http2_handler::handle_event(const short events) {
  std::cout << "fn:" << __func__ << ":" << __LINE__
            << " events:" << std::to_string(events) << std::endl;
  return 0;
}

std::int32_t http2_handler::tx(const std::uint8_t *data, ssize_t len) {

  ssize_t offset = 0;
  while (offset != len) {
    auto ret = write(handle(), data + offset, len - offset);
    if (ret < 0) {
      std::cout << "fn:" << __func__ << ":" << __LINE__
                << " could sent only bytes:" << offset << std::endl;
      return -1;
    }
    offset += ret;
  }

  return offset;
}

std::int32_t http2_handler::send_pending_data_to_peer() {
  const std::uint8_t *data_p = nullptr;
  ssize_t len = -1;
  while ((len = nghttp2_session_mem_send(get_nghttp2_session(), &data_p)) > 0) {
    auto sent_bytes = tx(data_p, len);
    (void)sent_bytes;
    std::cout << "fn:" << __func__ << ":" << __LINE__
              << " sent nbytes:" << sent_bytes << " to peer" << std::endl;
  }

  return len;
}

void http2_handler::clear_app_data(void) {
  auto stream_id = get_current_stream_id();
  if (stream_id > 0 && get_stream_data(stream_id) != nullptr) {
    // std::cout << "fn:" << __func__ << ":" << __LINE__ << " clearing app_data
    // for stream_id:" << stream_id << std::endl;
    get_stream_data(stream_id)->app_data(std::string());
  }
}

/**
 * @brief This is the entry function for nghttp2 library.Feed received data into
 *        nghttp2 library for heavy lifting and decoding HEADER or DATA Frame of
 *        HTTP2 protocol.
 */
int http2_handler::main(const std::int32_t &handle, const std::string &in,
                        std::string &out, std::string &path) {
  std::int64_t readlen;

  ssize_t offset = 0;
  ssize_t len = in.length();
  // std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__ << " in
  // length:" << len << std::endl;
  while (offset != len) {
    /**
     * @brief: nghttp2 library holds the control and does follwoing
     * - For Header Frame (1), It invokes
     *   -- on_begin_headers_callback
     *   -- on_header_callback - for all header fields
     *   -- on_frame_recv_callback - to let app know that complete Header is
     * received. Finally control is returned from nghttp2_session_mem_recv
     * - For Data Frame (0), It invokes
     *   -- on_data_chunk_recv_callback
     *   -- on_frame_recv_callback - to let app know that complete Data Frame is
     * received and Finally control is returned from nghttp2_session_mem_recv
     * */
    readlen = nghttp2_session_mem_recv(
        m_ctx_p.get(),
        reinterpret_cast<const std::uint8_t *>(in.data() + offset),
        len - offset);
    if (readlen < 0) {
      std::cout << "fn:" << __func__ << " line:" << __LINE__
                << " Fatal error:" << nghttp2_strerror((std::int32_t)readlen)
                << " handle:" << handle << std::endl;
      return -1;
    }
    offset += readlen;
  }
  // std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__ << " offset:"
  // << offset << std::endl;

  auto stream_id = get_current_stream_id();
  if (stream_id > 0 && !m_is_push_subscription_updates) {
    // std::cout <<"fn:" << __PRETTY_FUNCTION__ << " feed nbytes:"<< offset <<"
    // to nghttp2 library for processing HTTP2" << std::endl;
    build_headers_frame(stream_id);
    nghttp2_session_send(m_ctx_p.get());
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " RPC Name:" << get_stream_data(stream_id)->request_path()
              << std::endl;

    const auto &req_path = get_stream_data(stream_id)->request_path();
    if ((stream_id > 0) && (req_path == "Subscribe")) {
      m_is_push_subscription_updates = true;
    } else if (stream_id > 0 && req_path == "IsAlive") {
      respond_grpc_ok(stream_id);
      nghttp2_session_send(m_ctx_p.get());
      // const auto& req_path = get_stream_data(stream_id)->request_path();
      build_end_headers_frame(stream_id);
      m_is_push_subscription_updates = true;
    } else if (stream_id > 0 && (req_path == "PushSubscriptionUpdates")) {
      m_is_push_subscription_updates = true;
    }
  }

  if (stream_id > 0 && is_complete_data_frame_received()) {

    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " complete data-frame received"
              << " data-len:" << get_stream_data(stream_id)->app_data().length()
              << " stream-id:" << stream_id << " starts processing the data"
              << std::endl;

    out.assign(get_stream_data(stream_id)->app_data());
    path.assign(get_stream_data(stream_id)->request_path());
    clear_app_data();
    get_stream_data(stream_id)->reset_length();

    set_is_complete_data_frame_received(false);
    set_is_begin_frame_received(false);
  }

  /**
   * @brief give nghttp2 an opportunity to send any pending response
   * to peer. nghttp2 library will invoke on_send_callback2 to send
   * actual data to peer.
   * */
  auto rv = nghttp2_session_send(m_ctx_p.get());
  if (rv != 0) {
    std::cout << "Fatal error:" << nghttp2_strerror(rv) << std::endl;
    return -1;
  }

  return offset;
}

// new client is connected to this server
void http2_handler::handle_new_connection(const int &handle,
                                          const std::string &addr) {
  m_handle = handle;
  m_client_addr = addr;

  nghttp2_settings_entry iv[2] = {
      {NGHTTP2_SETTINGS_MAX_CONCURRENT_STREAMS, 100},
      {NGHTTP2_SETTINGS_MAX_FRAME_SIZE, 16777215},
      {SETTINGS_INITIAL_WINDOW_SIZE, 16777215}};
  //{NGHTTP2_SETTINGS_MAX_FRAME_SIZE, (16 * 1024)}};
  int rv;

  rv =
      nghttp2_submit_settings(m_ctx_p.get(), NGHTTP2_FLAG_NONE, iv, ARRLEN(iv));
  if (rv != 0) {
    std::cout << "fn:" << __func__ << ":" << __LINE__
              << "Fatal error:" << nghttp2_strerror(rv) << std::endl;
    // return -1;
  }
}

void http2_handler::handle_connection_close(std::int32_t handle) {
  std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
            << " connection is closed handle:" << handle << std::endl;
}

ssize_t http2_handler::on_send_callback2(nghttp2_session *ng_session,
                                         const uint8_t *data, size_t length,
                                         int flags, void *user_data) {
  (void)ng_session;
  (void)flags;

  http2_handler *ctx_p = static_cast<http2_handler *>(user_data);
#if 0
  std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ 
  << " sending data to the peer length:" << length
  << " stream-id:" << ctx_p->get_current_stream_id() 
  << " flags:" << std::to_string(flags) << std::endl;
#endif
  auto ret = ctx_p->tx(data, length);

  // std::cout << "fn:"<< __PRETTY_FUNCTION__ << ":" << __LINE__ << " flags:"<<
  // std::to_string(flags) <<" sent a packet of ret:"
  //           << ret << " length:" << length <<" on-handle:"<<
  //           ctx_p->handle()<< std::endl;
  return (ret);
}

/**
 * @brief This callback in invoked by nghttp2 library to deliver the
 *   decoded http2 Data frame to application. And it invokes
 * on_frame_recv_callback to let app know that complete data frame is received.
 * @return 0 upon success
 * */
std::int32_t http2_handler::on_data_chunk_recv_callback(
    nghttp2_session *session, uint8_t flags, int32_t stream_id,
    const uint8_t *data, size_t len, void *user_data) {

  (void)session;

  auto stream_data_p =
      static_cast<http2_handler *>(user_data)->get_stream_data(stream_id);
  std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
            << " data-len:" << len << " stream-id:" << stream_id
            << " flags:" << std::to_string(flags) << std::endl;
  if (stream_data_p == nullptr) {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " Fatal error: stream_data not found for stream_id:"
              << stream_id << std::endl;
    return -1;
  }

  if (!stream_data_p->length()) {
    // First data chunk received, extract the actual length of the message
    auto actual_length =
        ntohl(*reinterpret_cast<const std::uint32_t *>(&data[1]));
    stream_data_p->update_length(actual_length);
    // strip-off the grpc header of 5 bytes (is_compressed, message_length,
    // message_data)
    std::string tmp_data(reinterpret_cast<const char *>(data + 5), len - 5);
    stream_data_p->app_data(tmp_data);
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " actual_length:" << actual_length << std::endl;
  } else {
    if (stream_data_p->length() >= stream_data_p->app_data().length() + len) {
      std::string tmp_data(reinterpret_cast<const char *>(data), len);
      stream_data_p->app_data(tmp_data);
      std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
                << " collected data of length so far:"
                << stream_data_p->length() << std::endl;

    } else {
      auto remaining_length =
          (stream_data_p->app_data().length() + len) - stream_data_p->length();
      auto remaining_data =
          std::string(reinterpret_cast<const char *>(data), remaining_length);
      stream_data_p->app_data(remaining_data);
      std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
                << " extra data length:" << len - remaining_length
                << "len:" << len << " remaining_length:" << remaining_length
                << std::endl;
    }
  }
  return 0;
}

// This callback in invoked to mark the complete reception of either HEADER
// or DATA frame.
std::int32_t http2_handler::on_frame_recv_callback(nghttp2_session *ng_session,
                                                   const nghttp2_frame *frame,
                                                   void *user_data) {
  http2_handler *ctx_p = static_cast<http2_handler *>(user_data);
  (void)ng_session;

  switch (frame->hd.type) {
  case NGHTTP2_DATA: {
    // If client sent a DATA frame and this DATA ends the stream, auto-reply for
    // IsAlive

    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " NGHTTP2_DATA complete data-frame:"
              << std::to_string(frame->hd.type)
              << " stream-id:" << std::to_string(frame->hd.stream_id)
              << " flags:" << std::to_string(frame->hd.flags) << std::endl;
    //<< " data-len:" <<
    // ctx_p->get_stream_data(frame->hd.stream_id)->app_data().length() <<
    // std::endl;

    if (frame->hd.stream_id > 0) {
      auto stream_p = ctx_p->get_stream_data(frame->hd.stream_id);
      std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
                << " NGHTTP2_DATA stream-id:" << frame->hd.stream_id
                << "frame->hd.length:" << frame->hd.length
                << " received-length:" << stream_p->length() << std::endl;
      if (stream_p->length() == stream_p->app_data().length()) {
        ctx_p->set_is_complete_data_frame_received(true);
        stream_p->reset_length();
        std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
                  << " complete data-frame:" << std::to_string(frame->hd.type)
                  << " stream-id:" << std::to_string(frame->hd.stream_id)
                  << " flags:" << std::to_string(frame->hd.flags) << std::endl;
      }
    }
  } break;
  case NGHTTP2_HEADERS:
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " NGHTTP2_HEADERS complete header-frame:"
              << std::to_string(frame->hd.type)
              << " stream-id:" << std::to_string(frame->hd.stream_id)
              << std::endl;
    /* Check that the client request has finished */
    if (frame->hd.flags & NGHTTP2_FLAG_END_STREAM) {
      std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
                << " complete header-frame for end-stream:"
                << std::to_string(frame->hd.type)
                << " stream-id:" << std::to_string(frame->hd.stream_id)
                << " flags:" << std::to_string(frame->hd.flags) << std::endl;
    }
    break;

  default:
    break;
  }
  return 0;
}

std::int32_t http2_handler::on_request_recv(std::int32_t stream_id) {
  // int fd;
  std::vector<nghttp2_nv> hdrs = {{MAKE_NV(":status", "200")}};

  (void)hdrs;
  (void)stream_id;
  return 0;
}

int http2_handler::on_stream_close_callback(nghttp2_session *ng_session,
                                            std::int32_t stream_id,
                                            std::uint32_t error_code,
                                            void *user_data) {
  http2_handler *ctx_p = static_cast<http2_handler *>(user_data);
  // ctx_p->delete_stream_data(stream_id);
  // std::cout <<"fn:" << __PRETTY_FUNCTION__ << " stream_id:"<< stream_id << "
  // is closed" << std::endl;
  (void)ng_session;
  (void)error_code;
  // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " deleting
  // stream_data for stream_id:" << stream_id << std::endl;
  ctx_p->delete_stream_data(stream_id);
  ctx_p->set_current_stream_id(0);
  ctx_p->m_is_push_subscription_updates = false;
  return 0;
}

/**
 * @brief This function is called by nghttp2 library to
 * deliver the header's fields to application for HEADER
 * frame and finally invoked on_frame_recv_callback to let
 * application know that complete HEADER is received.
 */
std::int32_t http2_handler::on_header_callback(
    nghttp2_session *ng_session, const nghttp2_frame *frame,
    const std::uint8_t *name, size_t namelen, const std::uint8_t *value,
    size_t valuelen, std::uint8_t flags, void *user_data) {

  http2_handler *ctx_p = static_cast<http2_handler *>(user_data);
  std::string PATH(":path");
  std::string name_str(reinterpret_cast<const char *>(name), namelen);
  std::string value_str(reinterpret_cast<const char *>(value), valuelen);

  (void)ng_session;
  (void)flags;

  // std::cout <<"fn:"<< __PRETTY_FUNCTION__ << ":" << __LINE__ << " flags:" <<
  // std::to_string(flags)
  //           << "frame-type:" <<std::to_string(frame->hd.type)
  //           << std::endl;

  switch (frame->hd.type) {
  case NGHTTP2_HEADERS:
    if (frame->headers.cat != NGHTTP2_HCAT_REQUEST) {
      break;
    }

    if (name_str.length() == PATH.length() && PATH == name_str) {
      auto end_pos = value_str.find('?');
      if (end_pos != std::string::npos) {
        auto path = value_str.substr(0, end_pos);
        auto stream_data_p = ctx_p->get_stream_data(frame->hd.stream_id);
        if (stream_data_p == nullptr) {
          std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
                    << " Fatal error: stream_data not found for stream_id:"
                    << frame->hd.stream_id << std::endl;
          return -1;
        }
        stream_data_p->request_path(ctx_p->percent_decode(path));
      } else {
        size_t last_slash_pos = value_str.rfind('/');
        std::string method_name = value_str.substr(last_slash_pos + 1);
        ctx_p->get_stream_data(frame->hd.stream_id)->request_path(method_name);
      }

      // std::cout <<"fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__ << "
      // name-str:"<< name_str <<" value-str:"<< value_str << " path:"
      //         << ctx_p->get_stream_data(frame->hd.stream_id)->request_path()
      //         << std::endl;
    }

    break;
  }
  return 0;
}

/**
 * @brief HEADERS frame is exchanged to create a stream for a given
 * TCP connection.
 * */

int http2_handler::on_begin_headers_callback(nghttp2_session *ng_session,
                                             const nghttp2_frame *frame,
                                             void *user_data) {
  http2_handler *ctx_p = static_cast<http2_handler *>(user_data);
  (void)ng_session;

  if (frame->hd.type != NGHTTP2_HEADERS ||
      frame->headers.cat != NGHTTP2_HCAT_REQUEST) {
    return 0;
  }

  // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " checking
  // if stream_data is found for stream_id:" << frame->hd.stream_id <<
  // std::endl;
  ctx_p->set_current_stream_id(frame->hd.stream_id);
  if (!ctx_p->is_stream_data_found(frame->hd.stream_id)) {
    // std::cout << "fn:" << __PRETTY_FUNCTION__ <<":" << __LINE__ << " adding
    // stream_data for stream_id:" << frame->hd.stream_id << std::endl;
    auto stream_data_p = std::make_unique<stream_data>();
    stream_data_p->stream_id(frame->hd.stream_id);
    stream_data_p->app_data(std::string());
    stream_data_p->request_path(std::string());
    ctx_p->add_stream_data(frame->hd.stream_id, std::move(stream_data_p));
  } else {
    std::cout << "fn:" << __PRETTY_FUNCTION__ << ":" << __LINE__
              << " stream_data already exists for stream_id:"
              << frame->hd.stream_id << std::endl;
  }
  return 0;
}

#endif
