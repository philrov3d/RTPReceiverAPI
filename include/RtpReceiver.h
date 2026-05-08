#ifndef DWE_RTP_RECEIVER
#define DWE_RTP_RECEIVER

#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <cstdint>
#include <iostream>
#include <vector>
#include <thread>
#include <cstring>
#include <atomic>
#include "thread_safe_queue.h"

namespace dwe
{

#pragma pack(push, 1)
  struct RtpHeader
  {
    uint8_t v_p_x_cc;   // Version (2 bits), Padding, Extension, CSRC count
    uint8_t m_pt;       // Marker (1 bit) + Payload Type (7 bits)
    uint16_t seq;       // Sequence number
    uint32_t timestamp; // RTP timestamp
    uint32_t ssrc;      // Synchronization source

    [[nodiscard]] uint8_t version() const noexcept
    {
      return static_cast<uint8_t>((v_p_x_cc >> 6) & 0x03);
    }
    [[nodiscard]] bool padding() const noexcept
    {
      return (v_p_x_cc & 0x20) != 0;
    }
    [[nodiscard]] bool extension() const noexcept
    {
      return (v_p_x_cc & 0x10) != 0;
    }
    [[nodiscard]] uint8_t csrc_count() const noexcept
    {
      return static_cast<uint8_t>(v_p_x_cc & 0x0F);
    }
    [[nodiscard]] bool marker() const noexcept
    {
      return (m_pt & 0x80) != 0;
    }
    [[nodiscard]] uint8_t payload_type() const noexcept
    {
      return static_cast<uint8_t>(m_pt & 0x7F);
    }
  };

  struct FrameHeader
  {
    uint64_t left_size, right_size;
  };

  struct FrameData
  {
    // Left and right JPEG data
    std::vector<uint8_t> left, right;
  };

  struct FrameStats
  {
    unsigned int invalid_frames;
    unsigned int fps;
  };

#pragma pack(pop)

  class RtpReceiver
  {

  private:
    bool process_frame(uint8_t *payload, size_t len)
    {
      // Assuming little endian for host
      FrameHeader frame_header{};
      std::memcpy(&frame_header, payload, sizeof(FrameHeader));

      if (frame_header.left_size + frame_header.right_size + sizeof(FrameHeader) > len)
      {
        std::cerr << "Invalid frame." << std::endl;
        return false;
      }

      FrameData data;
      data.left.assign(payload + sizeof(FrameHeader), payload + sizeof(FrameHeader) + frame_header.left_size);
      data.right.assign(payload + sizeof(FrameHeader) + frame_header.left_size, payload + len);

      queue.Push(std::move(data));

      return true;
    }

    void set_socket_timeout_(int sock, long microseconds)
    {
      struct timeval timeout;
      timeout.tv_sec = 0;
      timeout.tv_usec = microseconds;

      if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0)
      {
        std::cerr << "Error setting timeout on socket\n";
      }
    }

    void run_loop_()
    {
      uint16_t last_seq = 0;
      while (!should_stop_)
      {
        recbuf.clear();

        set_socket_timeout_(m_sock, 100000);
        ssize_t n = recv(m_sock, recbuf.data(), 65535, 0);

        if (n < 0)
        {
          if (errno != EAGAIN && errno != EWOULDBLOCK) {
            std::cerr << "Error running recv\n";
          }
          continue;
        }

        RtpHeader hdr{};
        std::memcpy(&hdr, recbuf.data(), sizeof(RtpHeader));

        uint8_t *data = recbuf.data();
        payload_buffer.insert(payload_buffer.end(), data + sizeof(RtpHeader), data + n);

        if (hdr.marker())
        {
          // read payload buffer
          if (process_frame(payload_buffer.data(), payload_buffer.size()))
          {
            frames_since_last_stat_++;
          }
          payload_buffer.clear();
        }
      }
    }

  public:
    ThreadSafeQueue<FrameData> queue;

    RtpReceiver(bool debug = false) : recbuf(65535), debug(debug) {}

    bool start(uint16_t port)
    {
      m_sock = socket(AF_INET, SOCK_DGRAM, 0);

      struct sockaddr_in addr;
      addr.sin_addr.s_addr = htonl(INADDR_ANY);
      addr.sin_port = htons(port);
      addr.sin_family = AF_INET;

      bind(m_sock, (struct sockaddr *)&addr, sizeof(addr));

      thread_ = std::thread([this]()
                            { run_loop_(); });

      return true;
    }

    ~RtpReceiver()
    {
      should_stop_ = true;
      if (thread_.joinable())
        thread_.join();
    }

  private:
    std::vector<uint8_t> recbuf;
    std::vector<uint8_t> payload_buffer;
    std::thread thread_;
    std::atomic_bool should_stop_{false};
    bool debug = false;
    unsigned int frames_since_last_stat_ = 0;
    int m_sock = 0;
  };

}

#endif