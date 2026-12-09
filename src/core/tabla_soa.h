// 按服务器 `ObjId` 索引的列式表（struct of arrays）。每列是一个连续的 `std::vector`。删行与最后一行交换（swap-remove），表总是紧凑，系统走 0..n−1 没有空洞。每次删都保持`
// ObjId -> Slot` 的映射一致。 ``` TablaSoa<u16, u16, u8> t;           // 列 x、y、heading Slot s = t.insertar(id); t.col<0>(
// )[s] = 32691; ```
#pragma once
#include <cassert>
#include <span>
#include <tuple>
#include <vector>
#include "core/mapa_hash.h"

namespace lin {

template <typename... Cols>
class TablaSoa {
// 行数。
public:
    size_t tamano() const { return ids_.size(); }
    // 各行对应的服务器 ObjId（连续存放）。
    const std::vector<ObjId>& ids() const { return ids_; }

    template <size_t I>
    auto& col() { return std::get<I>(cols_); }
    template <size_t I>
    const auto& col() const { return std::get<I>(cols_); }

    // 按 ObjId 取槽位；没有返回 SIN_SLOT。
    Slot buscar(ObjId id) const {
        const u32* s = indice_.buscar(id);
        return s ? *s : SIN_SLOT;
    }

    // 插入一行默认值；id 已在就返回它的 slot。
    // 插入一行默认值；id 已存在则返回原槽位。
    Slot insertar(ObjId id) {
        Slot s = buscar(id);
        if (s != SIN_SLOT) return s;
        s = static_cast<Slot>(ids_.size());
        ids_.push_back(id);
        std::apply([](auto&... c) { (c.emplace_back(), ...); }, cols_);
        indice_.poner(id, s);
        return s;
    }

    // 删除一行：用最后一行换过来填坑，保证表始终紧凑。
    bool quitar(ObjId id) {
        Slot s = buscar(id);
        if (s == SIN_SLOT) return false;
        Slot ultimo = static_cast<Slot>(ids_.size() - 1);
        if (s != ultimo) {
            ids_[s] = ids_[ultimo];
            std::apply([&](auto&... c) { ((c[s] = std::move(c[ultimo])), ...); }, cols_);
            indice_.poner(ids_[s], s);
        }
        ids_.pop_back();
        std::apply([](auto&... c) { (c.pop_back(), ...); }, cols_);
        indice_.quitar(id);
        return true;
    }

    // 重排行：第 i 行变成原来在 `orden[i]` 那行的（0..n−1 的一个排列）。分配内存：只给用户动作，不在帧里。
    // 按给定顺序重排所有列（会分配内存，只用于用户操作，不在帧里）。
    void reordenar(std::span<const Slot> orden) {
        assert(orden.size() == ids_.size());
        permutar(ids_, orden);
        std::apply([&](auto&... c) { (permutar(c, orden), ...); }, cols_);
        for (Slot s = 0; s < ids_.size(); ++s) indice_.poner(ids_[s], s);
    }

    // 清空整张表。
    void limpiar() {
        ids_.clear();
        std::apply([](auto&... c) { (c.clear(), ...); }, cols_);
        indice_.limpiar();
    }

// 辅助函数：按槽位顺序就地把一列重排。
private:
    template <typename V>
    static void permutar(V& c, std::span<const Slot> orden) {
        V nueva;
        nueva.reserve(c.size());
        for (Slot s : orden) nueva.push_back(std::move(c[s]));
        c.swap(nueva);
    }

    std::vector<ObjId> ids_;
    std::tuple<std::vector<Cols>...> cols_;
    MapaHash indice_;
};

}  // lin 命名空间结束
