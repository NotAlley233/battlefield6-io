#include "bf6io/game_reader.hpp"

#include <algorithm>
#include <cstring>

#include "bf6io/offsets.hpp"

namespace bf6io {

GameReader::GameReader(MemoryBackend& memory, std::uint64_t module_base)
    : memory_(memory), base_(module_base) {}

bool GameReader::read_matrix(Mat4& out) const {
    std::uint64_t root = 0;
    if (!memory_.read_object(base_ + offsets::kRenderRootRva, root) || root == 0) {
        return false;
    }

    std::uint64_t view = 0;
    if (!memory_.read_object(root + offsets::kRenderViewOffset, view) || view == 0) {
        return false;
    }

    return memory_.read(view + offsets::kViewProjectionOffset, out.m.data(), sizeof(float) * out.m.size());
}

bool GameReader::read_bones(std::uint64_t bone_component, Actor& out) const {
    if (bone_component == 0) {
        return false;
    }

    std::uint64_t bone_array = 0;
    if (!memory_.read_object(bone_component + offsets::kBoneArrayOffset, bone_array) || bone_array == 0) {
        return false;
    }

    constexpr std::size_t kReadBones = 11;
    std::array<std::uint8_t, kReadBones * offsets::kBoneStride> raw{};
    if (memory_.read(bone_array, raw.data(), raw.size())) {
        out.bone_count = std::min(kReadBones, out.bones.size());
        for (std::size_t i = 0; i < out.bone_count; ++i) {
            std::memcpy(&out.bones[i], raw.data() + i * offsets::kBoneStride + offsets::kBoneTranslation,
                        sizeof(Vec3));
        }
        return true;
    }

    out.bone_count = out.bones.size();
    for (std::size_t i = 0; i < out.bones.size(); ++i) {
        const std::uint64_t address =
            bone_array + static_cast<std::uint64_t>(i) * offsets::kBoneStride + offsets::kBoneTranslation;
        if (!memory_.read_object(address, out.bones[i])) {
            out.bone_count = i;
            break;
        }
    }

    return out.bone_count > 0;
}

bool GameReader::read_actor(std::uint64_t entity, Actor& out) const {
    out = {};
    out.address = entity;

    if (entity == 0) {
        return false;
    }

    if (!memory_.read_object(entity + offsets::kEntityPosition, out.position)) {
        return false;
    }

    if (!memory_.read_object(entity + offsets::kEntityTeam, out.team)) {
        out.team = 0;
    }

    std::uint64_t health_component = 0;
    if (memory_.read_object(entity + offsets::kEntityHealthComponent, health_component) && health_component != 0) {
        if (!memory_.read_object(health_component + offsets::kHealthOffset, out.health)) {
            out.health = 0.0f;
        }
    }

    std::uint64_t visibility_component = 0;
    if (memory_.read_object(entity + offsets::kEntityVisibilityComponent, visibility_component) &&
        visibility_component != 0) {
        std::int32_t state = 0;
        if (memory_.read_object(visibility_component + offsets::kVisibilityOffset, state)) {
            out.visible = (state != 0);
        }
    }

    std::uint64_t bone_component = 0;
    if (memory_.read_object(entity + offsets::kEntityBoneComponent, bone_component)) {
        read_bones(bone_component, out);
    }

    return true;
}

bool GameReader::read_records_bulk(std::vector<EntityRecord>& out) const {
    out.clear();

    std::uint32_t count = 0;
    if (!memory_.read_object(base_ + offsets::kRecordCounterRva, count)) {
        return false;
    }

    count = std::min<std::uint32_t>(count, kRecordReadLimit);
    out.resize(count);
    if (count == 0) {
        return true;
    }

    return memory_.read(base_ + offsets::kRecordBufferRva, out.data(), count * sizeof(EntityRecord));
}

bool GameReader::read_records(std::vector<EntityRecord>& out) const {
    if (read_records_bulk(out)) {
        return true;
    }

    out.clear();
    std::uint32_t count = 0;
    if (!memory_.read_object(base_ + offsets::kRecordCounterRva, count)) {
        return false;
    }

    count = std::min<std::uint32_t>(count, kRecordReadLimit);
    out.resize(count);

    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint64_t address = base_ + offsets::kRecordBufferRva + static_cast<std::uint64_t>(i) * sizeof(EntityRecord);
        if (!memory_.read_object(address, out[i])) {
            out.resize(i);
            return i > 0;
        }
    }

    return true;
}

bool GameReader::read_record_actor(const EntityRecord& record, Actor& out) const {
    out = {};
    out.team = record.team;

    std::uint64_t health_component = record.health_component;
    if (health_component != 0) {
        memory_.read_object(health_component + offsets::kHealthOffset, out.health);
    }

    std::uint64_t visibility_component = record.visibility_component;
    if (visibility_component != 0) {
        std::int32_t state = 0;
        if (memory_.read_object(visibility_component + offsets::kVisibilityOffset, state)) {
            out.visible = (state != 0);
        }
    }

    if (!read_bones(record.bone_component, out)) {
        return false;
    }

    out.position = out.bones[0];
    return true;
}

}  // namespace bf6io
