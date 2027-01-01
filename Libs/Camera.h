#pragma once

#include "engine.h"

struct CameraTransform
{
	Math::float3 position = { 0.0f, 0.0f, 0.0f };
	Math::quat rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
};

Math::float3 CameraGetRight(const CameraTransform& transform);
Math::float3 CameraGetUp(const CameraTransform& transform);
Math::float3 CameraGetForward(const CameraTransform& transform);
Math::float4x4 CameraToViewMatrix(const CameraTransform& transform);

struct CameraView
{
	Math::float4x4 projection;
	Math::float4x4 viewProjection;
	Math::float4x4 view;
	float fov = 45.0f;
	float nearPlane = 0.1f;
	float farPlane = 100.0f;
};

void CameraUpdateProjection(CameraView& view, uint32 width, uint32 height);
void CameraUpdateMatrices(CameraView& view, const CameraTransform& transform);

struct OrbitCamera
{
	CameraTransform transform;
	CameraView view;
	float rotationSpeed = 4.0f;
	float distance = 5.0f;
	Math::float3 focalPoint = { 0.0f, 0.0f, 0.0f };
	Math::float2 initialMousePosition = { 0.0f, 0.0f };
	bool dragging = false;
	bool overrideTransform = false;

	OrbitCamera() = default;
	OrbitCamera(float fov, float aspectRatio, float nearPlane, float farPlane);
};

float CameraZoomSpeed(float dist);
void CameraSetViewportSize(OrbitCamera& camera, uint32 width, uint32 height);
void CameraFocus(OrbitCamera& camera, Math::float3 position, float focusDistance);
void CameraAddScroll(OrbitCamera& camera, float scrollY);
void CameraUpdateView(OrbitCamera& camera);
void CameraUpdate(OrbitCamera& camera, const Core::Window& window, Core::Timestep ts);

struct FlyCamera
{
	CameraTransform transform;
	CameraView view;
	float speed = 10.0f;
	Math::float2 initialMousePosition = { 0.0f, 0.0f };
	bool dragging = false;

	FlyCamera() = default;
	FlyCamera(float fov, float aspectRatio, float nearPlane, float farPlane, float moveSpeed = 10.0f);
};

void CameraSetViewportSize(FlyCamera& camera, uint32 width, uint32 height);
void CameraFocus(FlyCamera& camera, Math::float3 position, float distance);
void CameraAddScroll(FlyCamera& camera, float scrollY);
void CameraUpdateView(FlyCamera& camera);
void CameraUpdate(FlyCamera& camera, const Core::Window& window, Core::Timestep ts);

#ifdef CAMERA_IMPLEMENTATION

Math::float3 CameraGetRight(const CameraTransform& transform) { return transform.rotation * Math::float3(1.0f, 0.0f, 0.0f); }

Math::float3 CameraGetUp(const CameraTransform& transform) { return transform.rotation * Math::float3(0.0f, 1.0f, 0.0f); }

Math::float3 CameraGetForward(const CameraTransform& transform) { return transform.rotation * Math::float3(0.0f, 0.0f, 1.0f); }

Math::float4x4 CameraToViewMatrix(const CameraTransform& transform)
{
	const Math::quat q = Math::normalize(transform.rotation);
	const Math::quat invRot = { -q.x, -q.y, -q.z, q.w };
	const Math::float3 invPos = invRot * (-transform.position);
	return Math::transformMatrix(invPos, invRot, { 1.0f, 1.0f, 1.0f });
}

void CameraUpdateProjection(CameraView& view, uint32 width, uint32 height)
{
	if (height == 0)
		return;
	const float aspectRatio = (float)width / (float)height;
	view.projection = Math::perspective(Math::radians(view.fov), aspectRatio, view.nearPlane, view.farPlane);
}

void CameraUpdateMatrices(CameraView& view, const CameraTransform& transform)
{
	view.view = CameraToViewMatrix(transform);
	view.viewProjection = view.projection * view.view;
}

OrbitCamera::OrbitCamera(float fov, float aspectRatio, float nearPlane, float farPlane)
{
	view.fov = fov;
	view.nearPlane = nearPlane;
	view.farPlane = farPlane;
	view.projection = Math::perspective(Math::radians(view.fov), aspectRatio, view.nearPlane, view.farPlane);
	CameraUpdateView(*this);
}

float CameraZoomSpeed(float dist)
{
	float speed = Math::exp(dist / 5.0f) - 1.0f;
	speed = Math::min(Math::max(speed, 0.3f), 100.0f);
	return speed;
}

void CameraSetViewportSize(OrbitCamera& camera, uint32 width, uint32 height)
{
	CameraUpdateProjection(camera.view, width, height);
}

void CameraFocus(OrbitCamera& camera, Math::float3 position, float focusDistance)
{
	camera.focalPoint = position;
	camera.distance = focusDistance;
	camera.transform.position = camera.focalPoint + CameraGetForward(camera.transform) * camera.distance;
	CameraUpdateView(camera);
}

void CameraAddScroll(OrbitCamera& camera, float scrollY)
{
	if (Math::abs(scrollY) > 0.0f)
	{
		camera.distance = Math::max(0.0f, camera.distance - scrollY * 0.5f);
		if (!camera.overrideTransform)
			camera.transform.position = camera.focalPoint + CameraGetForward(camera.transform) * camera.distance;
		CameraUpdateView(camera);
	}
}

void CameraUpdateView(OrbitCamera& camera)
{
	CameraUpdateMatrices(camera.view, camera.transform);
}

void CameraUpdate(OrbitCamera& camera, const Core::Window& window, Core::Timestep ts)
{
	(void)ts;
	const Math::float2 mouse = Core::Input::GetMousePosition();
	const Math::float2 delta = (mouse - camera.initialMousePosition) * 0.001f;
	camera.initialMousePosition = mouse;

	if (!Core::IsWindowFocused(window))
	{
		if (camera.dragging)
		{
			Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
			camera.dragging = false;
		}
		return;
	}

	if (Core::Input::IsMouseButtonPressed(Core::MouseKey_Middle))
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Disabled);
		camera.dragging = true;
	}
	else if (Core::Input::IsMouseButtonReleased(Core::MouseKey_Middle) && camera.dragging)
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
		camera.dragging = false;
	}

	if (camera.dragging && Core::Input::IsMouseButtonDown(Core::MouseKey_Middle))
	{
		const bool shiftDown = Core::Input::IsKeyDown(Core::Key_LeftShift) || Core::Input::IsKeyDown(Core::Key_RightShift);
		const bool ctrlDown = Core::Input::IsKeyDown(Core::Key_LeftControl) || Core::Input::IsKeyDown(Core::Key_RightControl);

		if (shiftDown)
		{
			camera.focalPoint = camera.focalPoint - CameraGetRight(camera.transform) * (delta.x * camera.distance);
			camera.focalPoint = camera.focalPoint + CameraGetUp(camera.transform) * (delta.y * camera.distance);
		}
		else if (ctrlDown)
		{
			camera.distance = Math::max(0.0f, camera.distance - delta.y * CameraZoomSpeed(camera.distance));
		}
		else
		{
			const float yaw = -delta.x * camera.rotationSpeed;
			const float pitch = -delta.y * camera.rotationSpeed;
			const Math::quat yawQuat = Math::angleAxis(yaw, Math::float3(0.0f, 1.0f, 0.0f));
			camera.transform.rotation = yawQuat * camera.transform.rotation;
			camera.transform.rotation = Math::angleAxis(pitch, CameraGetRight(camera.transform)) * camera.transform.rotation;
			camera.transform.rotation = Math::normalize(camera.transform.rotation);
		}
	}

	if (!camera.overrideTransform)
		camera.transform.position = camera.focalPoint + CameraGetForward(camera.transform) * camera.distance;

	CameraUpdateView(camera);
}

FlyCamera::FlyCamera(float fov, float aspectRatio, float nearPlane, float farPlane, float moveSpeed)
{
	view.fov = fov;
	view.nearPlane = nearPlane;
	view.farPlane = farPlane;
	speed = moveSpeed;
	transform.position = transform.position + CameraGetForward(transform) * 10.0f;
	view.projection = Math::perspective(Math::radians(view.fov), aspectRatio, view.nearPlane, view.farPlane);
	CameraUpdateView(*this);
}

void CameraSetViewportSize(FlyCamera& camera, uint32 width, uint32 height)
{
	CameraUpdateProjection(camera.view, width, height);
}

void CameraFocus(FlyCamera& camera, Math::float3 position, float distance)
{
	camera.transform.position = position + CameraGetForward(camera.transform) * distance;
	CameraUpdateView(camera);
}

void CameraAddScroll(FlyCamera& camera, float scrollY)
{
	if (Math::abs(scrollY) > 0.0f)
		camera.speed = Math::max(1.0f, camera.speed + scrollY * 2.0f);
}

void CameraUpdateView(FlyCamera& camera)
{
	CameraUpdateMatrices(camera.view, camera.transform);
}

void CameraUpdate(FlyCamera& camera, const Core::Window& window, Core::Timestep ts)
{
	const Math::float2 mouse = Core::Input::GetMousePosition();
	const Math::float2 delta = mouse - camera.initialMousePosition;
	camera.initialMousePosition = mouse;

	if (!Core::IsWindowFocused(window))
	{
		if (camera.dragging)
		{
			Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
			camera.dragging = false;
		}
		return;
	}

	const bool rightDown = Core::Input::IsMouseButtonDown(Core::MouseKey_Right);
	const bool middleDown = Core::Input::IsMouseButtonDown(Core::MouseKey_Middle);
	const bool rightPressed = Core::Input::IsMouseButtonPressed(Core::MouseKey_Right);
	const bool middlePressed = Core::Input::IsMouseButtonPressed(Core::MouseKey_Middle);

	if (rightPressed || middlePressed)
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Disabled);
		camera.dragging = true;
	}
	else if (!rightDown && !middleDown && camera.dragging)
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
		camera.dragging = false;
	}

	const float mouseSensitivity = 0.1f;
	const bool shiftDown = Core::Input::IsKeyDown(Core::Key_LeftShift) || Core::Input::IsKeyDown(Core::Key_RightShift);
	const bool ctrlDown = Core::Input::IsKeyDown(Core::Key_LeftControl) || Core::Input::IsKeyDown(Core::Key_RightControl);
	const float mult = shiftDown ? 4.0f : 1.0f;

	if (camera.dragging)
	{
		if (rightDown)
		{
			const float moveStep = (float)ts * camera.speed * mult;
			if (Core::Input::IsKeyDown(Core::Key_W))
				camera.transform.position = camera.transform.position - CameraGetForward(camera.transform) * moveStep;
			if (Core::Input::IsKeyDown(Core::Key_S))
				camera.transform.position = camera.transform.position + CameraGetForward(camera.transform) * moveStep;

			if (Core::Input::IsKeyDown(Core::Key_D))
				camera.transform.position = camera.transform.position + CameraGetRight(camera.transform) * moveStep;
			if (Core::Input::IsKeyDown(Core::Key_A))
				camera.transform.position = camera.transform.position - CameraGetRight(camera.transform) * moveStep;

			if (Core::Input::IsKeyDown(Core::Key_E))
				camera.transform.position = camera.transform.position + CameraGetUp(camera.transform) * moveStep;
			if (Core::Input::IsKeyDown(Core::Key_Q))
				camera.transform.position = camera.transform.position - CameraGetUp(camera.transform) * moveStep;

			const float yaw = -delta.x * (float)ts * mouseSensitivity;
			const float pitch = -delta.y * (float)ts * mouseSensitivity;
			const Math::quat yawQuat = Math::angleAxis(yaw, Math::float3(0.0f, 1.0f, 0.0f));
			camera.transform.rotation = yawQuat * camera.transform.rotation;
			camera.transform.rotation = Math::angleAxis(pitch, CameraGetRight(camera.transform)) * camera.transform.rotation;
			camera.transform.rotation = Math::normalize(camera.transform.rotation);
		}

		if (ctrlDown && middleDown)
			camera.transform.position = camera.transform.position - CameraGetForward(camera.transform) * (delta.y * (float)ts);

		if (shiftDown && middleDown)
		{
			camera.transform.position = camera.transform.position - CameraGetRight(camera.transform) * (delta.x * (float)ts);
			camera.transform.position = camera.transform.position + CameraGetUp(camera.transform) * (delta.y * (float)ts);
		}
	}

	CameraUpdateView(camera);
}

#endif // CAMERA_IMPLEMENTATION
