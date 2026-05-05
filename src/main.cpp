#include "RtpReceiver.h"
#include <opencv2/opencv.hpp>
#include <iostream>

int main()
{
  dwe::RtpReceiver receiver(true);
  if (!receiver.start(5600))
  {
    std::cerr << "Failed to start receiver" << std::endl;
    return -1;
  }

  while (true)
  {
    auto frame_data = receiver.queue.Pop();

    cv::Mat mat_left = cv::imdecode(frame_data.left, cv::IMREAD_COLOR);
    cv::Mat mat_right = cv::imdecode(frame_data.right, cv::IMREAD_COLOR);

    if (mat_left.empty() || mat_right.empty())
    {
      std::cerr << "Frame decoding failed!" << std::endl;
      continue;
    }

    cv::Mat combined;
    cv::hconcat(mat_left, mat_right, combined);

    const int target_width = 1280;

    int target_height = static_cast<int>(combined.rows * (static_cast<double>(target_width) / combined.cols));

    cv::Mat resized_preview;
    cv::resize(combined, resized_preview, cv::Size(target_width, target_height), 0, 0, cv::INTER_LINEAR);

    cv::imshow("Cameras", resized_preview);

    if (cv::waitKey(1) == 27)
    {
      break;
    }
  }

  return 0;
}