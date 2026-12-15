#pragma once

#include <imgui.h>
#include <algorithm>
#include <chrono>
#include <deque>
#include <functional>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>
#include "game_addrs.hpp"
#include "overlay.hpp"

inline size_t maxNotifications = 5;
inline std::chrono::seconds displayDuration = std::chrono::seconds(10);

// Sizes at the default GlobalFontScale of 2.0 and NotifySize of 1.0.
inline ImVec2 notificationSize = { 600, 100 };
inline float notificationSpacing = 10.0f;
inline float notificationTextScale = 1.5f;

class Notifications
{
private:
	struct Notification
	{
		std::string message;
		std::chrono::time_point<std::chrono::steady_clock> timestamp;
		int minDisplaySeconds;
        std::function<void()> onMouseClick;
	};

	std::deque<Notification> notifications;
	std::mutex notificationsMutex;

public:
	void add(const std::string& message, int minDisplaySeconds = 0, std::function<void()> onMouseClick = nullptr)
	{
		std::lock_guard<std::mutex> lock(notificationsMutex);
        notifications.push_back({ message, std::chrono::steady_clock::now(), minDisplaySeconds, onMouseClick });

		if (notifications.size() > maxNotifications)
			notifications.pop_front();
	}

	void render()
	{
		// Remove expired notifications
		auto now = std::chrono::steady_clock::now();
		{
			std::lock_guard<std::mutex> lock(notificationsMutex);

			while (!notifications.empty())
			{
				auto& front = notifications.front();

				auto duration = displayDuration;
				if (front.minDisplaySeconds > 0)
					duration = std::chrono::seconds(front.minDisplaySeconds);

				if (now - front.timestamp <= duration) // notif time hasn't elapsed yet?
					break;

				notifications.pop_front();
			}
		}

		if (Game::is_in_game())
		{
			if (Overlay::NotifyHideMode == Overlay::NotifyHideMode_AllRaces)
				return;

			if (Overlay::NotifyHideMode == Overlay::NotifyHideMode_OnlineRaces &&
				*Game::SumoNet_CurNetDriver && (*Game::SumoNet_CurNetDriver)->is_in_lobby() &&
				(*Game::game_mode == 3 || *Game::game_mode == 4))
				return;
		}

		if (!Overlay::NotifyEnable)
			return;

		// Latest notification goes against the right edge of the game's content,
		// which letterboxing pulls inward.
		const Overlay::ContentRect content = Overlay::content_rect();

		// The text already scales with the font, so the box has to as well.
		const float scale = Overlay::GlobalFontScale / 2.0f * Overlay::NotifySize;
		const ImVec2 boxSize{ notificationSize.x * scale, notificationSize.y * scale };
		const float spacing = notificationSpacing * scale;
		const float paddingX = 10.0f * scale;
		const float paddingY = 5.0f * scale;

		float startX = content.x + content.width - boxSize.x - paddingX;
		float curY = (content.height / 4.0f) - (notifications.size() * (boxSize.y + spacing) / 2.0f);

		std::lock_guard<std::mutex> lock(notificationsMutex);

		for (size_t i = 0; i < notifications.size(); ++i)
		{
			auto windowSize = boxSize;
			const auto& notification = notifications[i];

			ImGui::SetNextWindowPos(ImVec2(startX, curY));

			std::string windowName = "Notification " + std::to_string(i);
			ImGui::Begin(windowName.c_str(), nullptr, ImGuiWindowFlags_NoDecoration |
				ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove |
				ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);

            // Check for click on the notification
            if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                if (notification.onMouseClick)
                    notification.onMouseClick();

			ImGui::SetWindowFontScale(notificationTextScale * Overlay::NotifySize);

			// Split the message into lines
			std::vector<std::string> lines;
			if (notification.message.find("---") == std::string::npos)
				lines.push_back(notification.message); // notificiation doesn't have splitter, treat it as all single line for centering
			else
			{
				std::istringstream messageStream(notification.message);
				std::string line;
				while (std::getline(messageStream, line)) {
					lines.push_back(line);
				}
			}

			// Calculate total height for all lines
			float totalTextHeight = 0.0f;
			for (const auto& singleLine : lines) {
				ImVec2 lineSize = ImGui::CalcTextSize(singleLine.c_str(), nullptr, true, windowSize.x - paddingX * 2.0f);
				totalTextHeight += lineSize.y;
			}
			totalTextHeight += (lines.size() - 1) * ImGui::GetStyle().ItemSpacing.y;

			// Adjust window height if necessary
			if (totalTextHeight + paddingY * 8.0f > windowSize.y)
				windowSize.y = totalTextHeight + paddingY * 8.0f;

			ImGui::SetWindowSize(windowSize);

			curY += windowSize.y + spacing;

			// Center text block vertically
			float currentYOffset = (windowSize.y - totalTextHeight) / 2.0f;
			currentYOffset = std::max(currentYOffset, paddingY);

			for (const auto& singleLine : lines) {
				// Calculate individual line size
				ImVec2 lineSize = ImGui::CalcTextSize(singleLine.c_str(), nullptr, true, windowSize.x - paddingX * 2.0f);

				// Center line horizontally
				if (singleLine != "---")
				{
					float offsetX = (windowSize.x - lineSize.x) / 2.0f;
					offsetX = std::max(offsetX, paddingX);

					ImGui::SetCursorPos(ImVec2(offsetX, currentYOffset));
					ImGui::TextWrapped("%s", singleLine.c_str());
				}
				else
				{
					ImGui::SetCursorPos(ImVec2(0, currentYOffset + (paddingY * 3)));
					ImGui::Separator();
				}

				// Move down for the next line, including spacing
				currentYOffset += lineSize.y + ImGui::GetStyle().ItemSpacing.y;
			}

			ImGui::End();
		}
	}

	static Notifications instance;
};
