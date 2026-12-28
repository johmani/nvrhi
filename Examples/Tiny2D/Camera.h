#pragma once

#include "engine.h"

struct CameraTransform
{
	Math::float3 position = { 0.0f, 0.0f, 0.0f };
	Math::quat rotation = { 0.0f, 0.0f, 0.0f, 1.0f };

	Math::float3 GetRight() const;
	Math::float3 GetUp() const;
	Math::float3 GetForward() const;
	Math::float4x4 ToViewMatrix() const;
};

struct CameraView
{
	Math::float4x4 projection;
	Math::float4x4 viewProjection;
	Math::float4x4 view;
	float fov = 45.0f;
	float nearPlane = 0.1f;
	float farPlane = 100.0f;

	void UpdateProjection(uint32 width, uint32 height);
	void UpdateMatrices(const CameraTransform& transform);
};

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

	static float ZoomSpeed(float dist);
	void SetViewportSize(uint32 width, uint32 height);
	void Focus(Math::float3 position, float focusDistance);
	void AddScroll(float scrollY);
	void UpdateView();
	void OnUpdate(const Core::Window& window, Core::Timestep ts);
};

struct FlyCamera
{
	CameraTransform transform;
	CameraView view;
	float speed = 10.0f;
	Math::float2 initialMousePosition = { 0.0f, 0.0f };
	bool dragging = false;

	FlyCamera() = default;
	FlyCamera(float fov, float aspectRatio, float nearPlane, float farPlane, float moveSpeed = 10.0f);

	void SetViewportSize(uint32 width, uint32 height);
	void Focus(Math::float3 position, float distance);
	void AddScroll(float scrollY);
	void UpdateView();
	void OnUpdate(const Core::Window& window, Core::Timestep ts);
};

#ifdef CAMERA_IMPLEMENTATION

Math::float3 CameraTransform::GetRight() const { return rotation * Math::float3(1.0f, 0.0f, 0.0f); }
Math::float3 CameraTransform::GetUp() const { return rotation * Math::float3(0.0f, 1.0f, 0.0f); }
Math::float3 CameraTransform::GetForward() const { return rotation * Math::float3(0.0f, 0.0f, 1.0f); }

Math::float4x4 CameraTransform::ToViewMatrix() const
{
	const Math::quat q = Math::normalize(rotation);
	const Math::quat invRot = { -q.x, -q.y, -q.z, q.w };
	const Math::float3 invPos = invRot * (-position);
	return Math::transformMatrix(invPos, invRot, { 1.0f, 1.0f, 1.0f });
}

void CameraView::UpdateProjection(uint32 width, uint32 height)
{
	if (height == 0)
		return;
	const float aspectRatio = (float)width / (float)height;
	projection = Math::perspective(Math::radians(fov), aspectRatio, nearPlane, farPlane);
}

void CameraView::UpdateMatrices(const CameraTransform& transform)
{
	view = transform.ToViewMatrix();
	viewProjection = projection * view;
}

OrbitCamera::OrbitCamera(float fov, float aspectRatio, float nearPlane, float farPlane)
{
	view.fov = fov;
	view.nearPlane = nearPlane;
	view.farPlane = farPlane;
	view.projection = Math::perspective(Math::radians(view.fov), aspectRatio, view.nearPlane, view.farPlane);
	UpdateView();
}

float OrbitCamera::ZoomSpeed(float dist)
{
	float speed = Math::exp(dist / 5.0f) - 1.0f;
	speed = Math::min(Math::max(speed, 0.3f), 100.0f);
	return speed;
}

void OrbitCamera::SetViewportSize(uint32 width, uint32 height)
{
	view.UpdateProjection(width, height);
}

void OrbitCamera::Focus(Math::float3 position, float focusDistance)
{
	focalPoint = position;
	distance = focusDistance;
	transform.position = focalPoint + transform.GetForward() * distance;
	UpdateView();
}

void OrbitCamera::AddScroll(float scrollY)
{
	if (Math::abs(scrollY) > 0.0f)
	{
		distance = Math::max(0.0f, distance - scrollY * 0.5f);
		if (!overrideTransform)
			transform.position = focalPoint + transform.GetForward() * distance;
		UpdateView();
	}
}

void OrbitCamera::UpdateView()
{
	view.UpdateMatrices(transform);
}

void OrbitCamera::OnUpdate(const Core::Window& window, Core::Timestep ts)
{
	(void)ts;
	const Math::float2 mouse = Core::Input::GetMousePosition();
	const Math::float2 delta = (mouse - initialMousePosition) * 0.001f;
	initialMousePosition = mouse;

	if (!Core::IsWindowFocused(window))
	{
		if (dragging)
		{
			Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
			dragging = false;
		}
		return;
	}

	if (Core::Input::IsMouseButtonPressed(Core::MouseKey_Middle))
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Disabled);
		dragging = true;
	}
	else if (Core::Input::IsMouseButtonReleased(Core::MouseKey_Middle) && dragging)
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
		dragging = false;
	}

	if (dragging && Core::Input::IsMouseButtonDown(Core::MouseKey_Middle))
	{
		const bool shiftDown = Core::Input::IsKeyDown(Core::Key_LeftShift) || Core::Input::IsKeyDown(Core::Key_RightShift);
		const bool ctrlDown = Core::Input::IsKeyDown(Core::Key_LeftControl) || Core::Input::IsKeyDown(Core::Key_RightControl);

		if (shiftDown)
		{
			focalPoint = focalPoint - transform.GetRight() * (delta.x * distance);
			focalPoint = focalPoint + transform.GetUp() * (delta.y * distance);
		}
		else if (ctrlDown)
		{
			distance = Math::max(0.0f, distance - delta.y * ZoomSpeed(distance));
		}
		else
		{
			const float yaw = -delta.x * rotationSpeed;
			const float pitch = -delta.y * rotationSpeed;
			const Math::quat yawQuat = Math::angleAxis(yaw, Math::float3(0.0f, 1.0f, 0.0f));
			transform.rotation = yawQuat * transform.rotation;
			transform.rotation = Math::angleAxis(pitch, transform.GetRight()) * transform.rotation;
			transform.rotation = Math::normalize(transform.rotation);
		}
	}

	if (!overrideTransform)
		transform.position = focalPoint + transform.GetForward() * distance;

	UpdateView();
}

FlyCamera::FlyCamera(float fov, float aspectRatio, float nearPlane, float farPlane, float moveSpeed)
{
	view.fov = fov;
	view.nearPlane = nearPlane;
	view.farPlane = farPlane;
	speed = moveSpeed;
	transform.position = transform.position + transform.GetForward() * 10.0f;
	view.projection = Math::perspective(Math::radians(view.fov), aspectRatio, view.nearPlane, view.farPlane);
	UpdateView();
}

void FlyCamera::SetViewportSize(uint32 width, uint32 height)
{
	view.UpdateProjection(width, height);
}

void FlyCamera::Focus(Math::float3 position, float distance)
{
	transform.position = position + transform.GetForward() * distance;
	UpdateView();
}

void FlyCamera::AddScroll(float scrollY)
{
	if (Math::abs(scrollY) > 0.0f)
		speed = Math::max(1.0f, speed + scrollY * 2.0f);
}

void FlyCamera::UpdateView()
{
	view.UpdateMatrices(transform);
}

void FlyCamera::OnUpdate(const Core::Window& window, Core::Timestep ts)
{
	const Math::float2 mouse = Core::Input::GetMousePosition();
	const Math::float2 delta = mouse - initialMousePosition;
	initialMousePosition = mouse;

	if (!Core::IsWindowFocused(window))
	{
		if (dragging)
		{
			Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
			dragging = false;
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
		dragging = true;
	}
	else if (!rightDown && !middleDown && dragging)
	{
		Core::Input::SetCursorMode(Core::Cursor::Mode_Normal);
		dragging = false;
	}

	const float mouseSensitivity = 0.1f;
	const bool shiftDown = Core::Input::IsKeyDown(Core::Key_LeftShift) || Core::Input::IsKeyDown(Core::Key_RightShift);
	const bool ctrlDown = Core::Input::IsKeyDown(Core::Key_LeftControl) || Core::Input::IsKeyDown(Core::Key_RightControl);
	const float mult = shiftDown ? 4.0f : 1.0f;

	if (dragging)
	{
		if (rightDown)
		{
			const float moveStep = (float)ts * speed * mult;
			if (Core::Input::IsKeyDown(Core::Key_W))
				transform.position = transform.position - transform.GetForward() * moveStep;
			if (Core::Input::IsKeyDown(Core::Key_S))
				transform.position = transform.position + transform.GetForward() * moveStep;

			if (Core::Input::IsKeyDown(Core::Key_D))
				transform.position = transform.position + transform.GetRight() * moveStep;
			if (Core::Input::IsKeyDown(Core::Key_A))
				transform.position = transform.position - transform.GetRight() * moveStep;

			if (Core::Input::IsKeyDown(Core::Key_E))
				transform.position = transform.position + transform.GetUp() * moveStep;
			if (Core::Input::IsKeyDown(Core::Key_Q))
				transform.position = transform.position - transform.GetUp() * moveStep;

			const float yaw = -delta.x * (float)ts * mouseSensitivity;
			const float pitch = -delta.y * (float)ts * mouseSensitivity;
			const Math::quat yawQuat = Math::angleAxis(yaw, Math::float3(0.0f, 1.0f, 0.0f));
			transform.rotation = yawQuat * transform.rotation;
			transform.rotation = Math::angleAxis(pitch, transform.GetRight()) * transform.rotation;
			transform.rotation = Math::normalize(transform.rotation);
		}

		if (ctrlDown && middleDown)
			transform.position = transform.position - transform.GetForward() * (delta.y * (float)ts);

		if (shiftDown && middleDown)
		{
			transform.position = transform.position - transform.GetRight() * (delta.x * (float)ts);
			transform.position = transform.position + transform.GetUp() * (delta.y * (float)ts);
		}
	}

	UpdateView();
}

#endif // CAMERA_IMPLEMENTATION
