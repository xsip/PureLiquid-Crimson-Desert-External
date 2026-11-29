#include <RenderObjects/Position.h>
#include <CrimsonDesert/Structures/CPosition.h>
#include <CrimsonDesert/Structures/UIGamePlayControlCommonCurrencyIndicator.h>
#include <CrimsonDesert/Structures/ServerTransformSyncActorComponent.h>
#include <Overlay/RenderObject.h>
#include <Math/Vector.h>
#include <math/Matrix.h>
#undef min;
#undef max;
#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>
#include <cstdio>
#include <Overlay/View3D.h>

namespace RenderObjects {

    bool WorldToScreen2(
        const Vector3& world,
        const std::vector<float>& matrix,
        float screenWidth,
        float screenHeight,
        Vector3& screen)
    {
        if (matrix.size() < 16)
            return false;

        float clipX =
            world.x * matrix[0] +
            world.y * matrix[4] +
            world.z * matrix[8] +
            matrix[12];

        float clipY =
            world.x * matrix[1] +
            world.y * matrix[5] +
            world.z * matrix[9] +
            matrix[13];

        float clipW =
            world.x * matrix[3] +
            world.y * matrix[7] +
            world.z * matrix[11] +
            matrix[15];

        if (!std::isfinite(clipW) || clipW <= 0.001f)
            return false;

        float ndcX = clipX / clipW;
        float ndcY = clipY / clipW;

        if (!std::isfinite(ndcX) || !std::isfinite(ndcY))
            return false;

        screen.x = (ndcX + 1.0f) * 0.5f * screenWidth;
        screen.y = (1.0f - ndcY) * 0.5f * screenHeight;
        screen.z = clipW;

        return true;
    }


    bool WorldToScreen(
        const Vector& worldPos,
        Vector& screenPos,
        const ViewMatrix_t& viewProj,
        int screenWidth,
        int screenHeight)
    {
        // Multiply the world position by the view-projection matrix (row-major)
        float x = worldPos.x * viewProj.arrData[0][0] + worldPos.y * viewProj.arrData[1][0] + worldPos.z * viewProj.arrData[2][0] + viewProj.arrData[3][0];
        float y = worldPos.x * viewProj.arrData[0][1] + worldPos.y * viewProj.arrData[1][1] + worldPos.z * viewProj.arrData[2][1] + viewProj.arrData[3][1];
        float z = worldPos.x * viewProj.arrData[0][2] + worldPos.y * viewProj.arrData[1][2] + worldPos.z * viewProj.arrData[2][2] + viewProj.arrData[3][2];
        float w = worldPos.x * viewProj.arrData[0][3] + worldPos.y * viewProj.arrData[1][3] + worldPos.z * viewProj.arrData[2][3] + viewProj.arrData[3][3];

        // Clip check
        if (w < 0.0001f)
            return false;

        // Normalize device coordinates
        float invW = 1.0f / w;
        x *= invW;
        y *= invW;

        // Convert to screen space
        screenPos.x = (x * 0.5f + 0.5f) * screenWidth;
        screenPos.y = (1.0f - (y * 0.5f + 0.5f)) * screenHeight; // Invert Y for top-left origin

        return true;
    }
    std::vector<uintptr_t> offsets = {
    0x276D67A4BE0,
0x276D67A4C20,
0x276D7575048,
0x276D7575088,
0x276F292CF68,
0x276F292CFA8,
0x2772C08ED40,
0x2772C08ED80,
0x2772DFD7A20
    };
    struct Matrix4
    {
        float m[16];
    };

    static Matrix4 Multiply(const Matrix4& a, const Matrix4& b)
    {
        Matrix4 out{};

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                for (int k = 0; k < 4; k++)
                    out.m[r * 4 + c] +=
                    a.m[r * 4 + k] * b.m[k * 4 + c];

        return out;
    }

    static bool W2S(
        const Vector3& world,
        const Matrix4& matrix,
        float width,
        float height,
        Vector3& screen)
    {
        float x = world.x * matrix.m[0]
            + world.y * matrix.m[4]
            + world.z * matrix.m[8]
            + matrix.m[12];

        float y = world.x * matrix.m[1]
            + world.y * matrix.m[5]
            + world.z * matrix.m[9]
            + matrix.m[13];

        float w = world.x * matrix.m[3]
            + world.y * matrix.m[7]
            + world.z * matrix.m[11]
            + matrix.m[15];

        if (!std::isfinite(w) || w <= 0.001f)
            return false;

        float ndcX = x / w;
        float ndcY = y / w;

        if (!std::isfinite(ndcX) || !std::isfinite(ndcY))
            return false;

        screen.x = (ndcX + 1.0f) * width * 0.5f;
        screen.y = (1.0f - ndcY) * height * 0.5f;

        return true;
    }

    static Matrix4 ToMatrix(const std::vector<float>& values)
    {
        Matrix4 result{};

        if (values.size() >= 16)
            std::copy_n(values.begin(), 16, result.m);

        return result;
    }

    bool TryW2S(
        Vector3 world,
        const Matrix4& camera,
        const Matrix4& matrixA,
        const Matrix4& matrixB,
        const Matrix4& camera2,
        float width,
        float height,
        Vector3& screen,
        int& selected)
    {
        // Candidate matrices:
        Matrix4 candidates[10] = {
            matrixA,
            matrixB,
            camera,
            camera2,
            Multiply(camera, matrixA),
            Multiply(matrixA, camera),
            Multiply(camera, matrixB),
            Multiply(matrixB, camera),
            Multiply(camera2, matrixA),
            Multiply(matrixA, camera2)
        };

        for (int i = 0; i < 10; i++)
        {
            if (W2S(world, candidates[i], width, height, screen))
            {
                // Only accept coordinates inside a generous screen margin.
                if (screen.x >= -width && screen.x <= width * 2 &&
                    screen.y >= -height && screen.y <= height * 2)
                {
                    selected = i;
                    return true;
                }
            }
        }

        return false;
    }

    int start = 0;
    void Position::Render(ImVec2 displaySize, ImVec2 cursorPos, bool bMouseReleased, View3D* view3D) {
        char buf[128];
#ifdef RENDER_COINS
        char bufCoins[128];
#endif
        auto pPos = CrimsonDesert::CPosition::GetInstance();
        if (!pPos)
            return;
        Vector position = pPos->vLocalPos;
        snprintf(buf, sizeof(buf),
            "Position: %.2f %.2f %.2f",
            position.x, position.y, position.z);

#ifdef RENDER_COINS
        snprintf(bufCoins, sizeof(bufCoins),
            "Coins: %i\nFallDamage Status: %s",
            CrimsonDesert::UIGamePlayControlCommonCurrencyIndicator::GetInstance()->m_iCoins, CrimsonDesert::ServerTransformSyncActorComponent::IsFalldamageEnabled() ? "Enabled": "Disabled");
#endif
        ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(2, 0), ImVec2(250, 95), ImColor(0.0f, 0.0f, 0.0f, 0.5f),0.2f);
        ImGui::GetForegroundDrawList()->AddText(
            ImVec2(5, 25),
            ImColor(255, 0, 255, 230),
            buf
        );
        return; 
        Vector3 vScreen{};


        if (GetAsyncKeyState(VK_UP) & 1) {
            if (start + 1 < offsets.size()) {
                start++;
            }
            printf("OffsetIndex: %i\n", start);
        }
        if (GetAsyncKeyState(VK_DOWN) & 1) {
            if (start - 1 >= 0) {
                start--;
            }
            printf("OffsetIndex: %i\n", start);
        }
        auto matrix = pProc->ReadArray<float>(
            pExeMod->GetAddr() + 0x75B31A0, 16
        );

        // if (WorldToScreen({-669.68f,611.28f,-899.07f}, vScreen, pProc->ReadDirect<ViewMatrix_t>(offsets.at(start)), 1280, 720)) {
        Matrix4 camera = ToMatrix(
            pProc->ReadArray<float>(0x276D67A4BE0, 16));

        Matrix4 matrixA = ToMatrix(
            pProc->ReadArray<float>(pExeMod->GetAddr() + 0x75B31A0, 16));

        Matrix4 matrixB = ToMatrix(
            pProc->ReadArray<float>(pExeMod->GetAddr() + 0x75B31E0, 16));

        Matrix4 camera2 = ToMatrix(
            pProc->ReadArray<float>(0x276D67A4C20, 16));

        Vector3 screen{};
        int selected = -1;

        if (TryW2S(
            position, camera, matrixA, matrixB, camera2,
            1280, 720, screen, selected))
        {
            ImGui::GetForegroundDrawList()->AddText(
                ImVec2(screen.x, screen.y),
                IM_COL32(255, 0, 255, 230),
                "PLAYER");
        }

#ifdef RENDER_COINS
        ImGui::GetForegroundDrawList()->AddText(
            ImVec2(5, 35),
            ImColor(255, 0, 255, 230),
            bufCoins
        );
#endif
	}

}