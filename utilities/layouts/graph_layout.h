/**
 * @file graph_layout.h
 * @ingroup layouts
 * @brief Layout CRTP para grafos (`GraphLayout`): vértices en una elipse y una arista por conexión.
 */

#ifndef __LAYOUTS_GRAPH_LAYOUT_H__
#define __LAYOUTS_GRAPH_LAYOUT_H__

#include <cmath>
#include <sstream>
#include <string>
#include <algorithm>
#include "base_layout.h"

/** @brief Rol único: todos los nodos son vértices. */
enum class GraphRole { Vertex };

/** @brief Etiqueta = solo el dato del vértice (sin su lista de aristas). */
struct DefaultVertexFormatter {
    template <typename Node>
    std::string operator()(const Node& node) const {
        std::ostringstream oss;
        oss << node.value().value;
        return oss.str();
    }
};

/**
 * @class GraphLayout
 * @brief Dispone los vértices en una elipse; en grafos no dirigidos dibuja cada arista una vez.
 * @tparam Formatter Functor de formateo de vértices.
 */
template <typename Formatter = DefaultVertexFormatter>
class GraphLayout : public BaseLayout<GraphLayout<Formatter>, Formatter> {
    friend class BaseLayout<GraphLayout<Formatter>, Formatter>;
public:
    using Role = GraphRole;
    using Base = BaseLayout<GraphLayout<Formatter>, Formatter>;

    explicit GraphLayout(bool is_directed = false) : Base(is_directed) {}
    explicit GraphLayout(Formatter f, bool is_directed = false) : Base(std::move(f), is_directed) {}

protected:
    template <typename Graph>
    auto extract_topology_impl(const Graph& graph) const;

    template <typename Draft>
    void compute_coordinates_impl(Draft& draft) const;
};

template <typename Formatter>
template <typename Graph>
auto GraphLayout<Formatter>::extract_topology_impl(const Graph& graph) const {
    using NodePtr = const std::decay_t<decltype(*graph.begin())>*;
    using NodeT   = DraftNode<NodePtr, GraphRole>;
    LayoutDraft<NodeT> draft;

    TX i = 0;
    for (const auto& item : graph) {
        NodeT entry;
        entry.id      = i;
        entry.payload = &item;
        entry.role    = GraphRole::Vertex;
        draft.nodes.push_back(entry);

        for (const auto& edge : item.value().edges) {
            TX to = static_cast<TX>(edge.getRef());
            if (graph.directed() || i <= to)
                draft.edges.push_back(VisualEdge{i, to});
        }
        ++i;
    }
    return draft;
}

template <typename Formatter>
template <typename Draft>
void GraphLayout<Formatter>::compute_coordinates_impl(Draft& draft) const {
    auto& nodes = draft.nodes;
    size_t n = nodes.size();
    if (n == 1) return;

    TX maxLabel = 1;
    for (const auto& node : nodes)
        maxLabel = std::max(maxLabel, static_cast<TX>(visible_length(node.label)));

    TX rx = std::max<TX>(maxLabel + 4, static_cast<TX>(n) * 3);
    TX ry = std::max<TX>(3, static_cast<TX>(n));
    for (size_t k = 0; k < n; ++k) {
        double angle = 2.0 * M_PI * static_cast<double>(k) / static_cast<double>(n);
        nodes[k].x = rx + static_cast<TX>(std::round(rx * std::sin(angle)));
        nodes[k].y = ry - static_cast<TX>(std::round(ry * std::cos(angle)));
    }
}

#endif // __LAYOUTS_GRAPH_LAYOUT_H__
