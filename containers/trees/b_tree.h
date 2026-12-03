/**
 * @file b_tree.h
 * @ingroup containers
 * @brief Árbol B (B-Tree) genérico y thread-safe sobre la arquitectura `core/` (Traits + Mixins).
 *
 * Organización:
 *  - `b_tree_page.h` : `BTreePage` (lógica local de un nodo: split, borrow, merge) y
 *                      `BTreeIterator` (recorrido in-order).
 *  - `b_tree.h`      : Traits + `BaseBTree`, el contenedor. Decide CUÁNDO dividir o
 *                      fusionar y se conecta con `GeneralContainer` (mutex, mixins,
 *                      push_back, clear, begin, end).
 *
 * Contrato:
 *  - Orden `m`: cada página tiene como máximo `m` hijos, es decir `m-1` claves.
 *  - Toda página excepto la raíz tiene como mínimo `ceil(m/2) - 1` claves.
 *  - Claves únicas: insertar una clave ya existente no hace nada.
 *  - Todas las hojas están a la misma profundidad.
 */

#ifndef __B_TREE_H__
#define __B_TREE_H__
#include <ostream>
#include <string>
#include <utility>  // std::exchange
#include "../core/general_container.h"
#include "../core/mixins.h"
#include "../vector.h"
#include "b_tree_page.h"

// ============================================================================
// Traits y contenedor
// ============================================================================

template <typename T>
struct BTreeTraits {
    using Node            = GeneralNode<T>;
    using ForwardIterator = BTreeIterator<T>;
};

template <typename T>
struct BTreeAscTraits : public AscendingTraits<T>, public BTreeTraits<T> {};

template <typename T>
struct BTreeDescTraits : public DescendingTraits<T>, public BTreeTraits<T> {};

template <typename Traits, template <typename> typename... Mixins>
class BaseBTree;

/** @brief Árbol B con los mixins de consulta, impresión y lectura. */
template <typename Traits>
using BTree = BaseBTree<Traits, Callable, Applicable, Searchable, Printable, Readable>;

/**
 * @class BaseBTree
 * @brief Árbol B: claves únicas, ordenadas según `Traits::Compare`, cada una con su `Ref`.
 *
 * @tparam Traits Rasgos del árbol (`BTreeAscTraits` o `BTreeDescTraits`).
 * @tparam Mixins Mixins aplicados al contenedor.
 */
template <typename Traits, template <typename> typename... Mixins>
class BaseBTree : public GeneralContainer<Traits, Mixins...> {
public:
    using MySelf  = BaseBTree;
    using Parent  = GeneralContainer<Traits, Mixins...>;
    using typename Parent::value_type;
    using typename Parent::Node;
    using typename Parent::ForwardIterator;
    using Compare = typename Traits::Compare;
    using Page    = BTreePage<value_type>;
protected:
    using Parent::m_mutex;
    size_t m_order = 3;        /**< Máximo de hijos por página (mínimo 3). */
    size_t m_count = 0;        /**< Número total de claves. */
    Page*  m_pRoot = nullptr;  /**< Raíz del árbol. */

    static bool equal(const value_type& a, const value_type& b) {
        return !Compare()(a, b) && !Compare()(b, a);
    }

    bool insert(Page* page, const value_type& value, Ref ref);
    bool remove(Page* page, const value_type& value);
    Node removeMax(Page* page);
    void fixUnderflow(Page* parent, size_t i);
    void printPage(std::ostream& os, const Page* page, const std::string& prefix, bool last, bool root) const;

public:
    explicit BaseBTree(size_t order = 3) : m_order(order < 3 ? 3 : order) {}
    BaseBTree(const BaseBTree& other) : m_order(other.m_order) { this->copy_from(other); }
    BaseBTree(BaseBTree&& other) noexcept : m_order(other.m_order) { *this = std::move(other); }
    virtual ~BaseBTree() { clear(); }

    BaseBTree& operator=(const BaseBTree& other) {
        if (this != &other) {
            m_order = other.m_order;   // el orden se fija antes de reinsertar
            this->copy_from(other);
        }
        return *this;
    }
    BaseBTree& operator=(BaseBTree&& other) noexcept {
        this->move_from(other, [&] {
            m_order = other.m_order;
            m_count = std::exchange(other.m_count, 0);
            m_pRoot = std::exchange(other.m_pRoot, nullptr);
        });
        return *this;
    }

    /** @brief Inserta `(value, ref)`. Si `value` ya existe, no hace nada. */
    void push_back(const value_type& value, Ref ref = 0) override;
    /** @brief Elimina `value`. @return `true` si existía. */
    bool remove(const value_type& value);
    /** @brief Busca `value`. @return Puntero al nodo, o `nullptr` si no existe. */
    const Node* find(const value_type& value) const;
    bool contains(const value_type& value) const { return find(value) != nullptr; }

    /** @brief Vacía el árbol. */
    void clear() override {
        std::lock_guard lock(m_mutex);
        delete m_pRoot;
        m_pRoot = nullptr;
        m_count = 0;
    }
    /** @brief Reordena el árbol tras modificar valores con `ApplyFunction` (reinserta todo). */
    void rebuild() override;

    size_t size()  const { std::lock_guard lock(m_mutex); return m_count; }
    size_t order() const { return m_order; }
    /** @brief Número de niveles (0 si está vacío). */
    size_t height() const;

    /** @brief Dibuja la estructura de páginas del árbol, una página por línea. */
    std::ostream& print_tree(std::ostream& os) const;

    ForwardIterator begin() const override { return ForwardIterator(m_pRoot); }
    ForwardIterator end()   const override { return ForwardIterator(nullptr); }
};

// ------------------------------- Inserción ----------------------------------

template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::push_back(const value_type& value, Ref ref) {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot) m_pRoot = new Page(m_order);
    if (!insert(m_pRoot, value, ref)) return;   // ya existía
    ++m_count;
    // La raíz desbordada se divide creando una raíz nueva: así crece el árbol (hacia arriba).
    if (m_pRoot->isOverflow()) {
        Page* newRoot = new Page(m_order);
        newRoot->setChild(0, m_pRoot);
        newRoot->splitChild(0);
        m_pRoot = newRoot;
    }
}

/** @return `false` si la clave ya existía. Deja a `page` posiblemente desbordada. */
template <typename Traits, template <typename> typename... Mixins>
bool BaseBTree<Traits, Mixins...>::insert(Page* page, const value_type& value, Ref ref) {
    size_t i = page->findPlace(value, Compare());
    if (i < page->size() && equal(page->key(i).getValue(), value))
        return false;
    if (page->isLeaf()) {
        page->insertAt(i, Node(value, ref));
        return true;
    }
    Page* child = page->child(i);
    if (!insert(child, value, ref)) return false;
    if (child->isOverflow()) page->splitChild(i);   // el padre arregla al hijo
    return true;
}

// ------------------------------- Eliminación --------------------------------

template <typename Traits, template <typename> typename... Mixins>
bool BaseBTree<Traits, Mixins...>::remove(const value_type& value) {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot || !remove(m_pRoot, value)) return false;
    --m_count;
    // La raíz vacía desaparece: así decrece el árbol (desde arriba).
    if (m_pRoot->empty()) {
        Page* old = m_pRoot;
        m_pRoot = old->child(0);       // nullptr si era hoja
        old->setChild(0, nullptr);     // para que el destructor no libere al nuevo root
        delete old;
    }
    return true;
}

/** @return `true` si encontró y borró `value`. Deja a `page` posiblemente en subdesborde. */
template <typename Traits, template <typename> typename... Mixins>
bool BaseBTree<Traits, Mixins...>::remove(Page* page, const value_type& value) {
    size_t i = page->findPlace(value, Compare());
    bool found = i < page->size() && equal(page->key(i).getValue(), value);

    if (page->isLeaf()) {
        if (!found) return false;
        page->removeAt(i);
        return true;
    }
    if (found) {
        // Nodo interno: se reemplaza por su predecesor (la mayor clave del subárbol izquierdo).
        page->key(i) = removeMax(page->child(i));
    } else if (!remove(page->child(i), value)) {
        return false;
    }
    fixUnderflow(page, i);
    return true;
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBTree<Traits, Mixins...>::removeMax(Page* page) -> Node {
    if (page->isLeaf())
        return page->removeAt(page->size() - 1);
    size_t last = page->size();
    Node max = removeMax(page->child(last));
    fixUnderflow(page, last);
    return max;
}

/** @brief Si el hijo `i` quedó con menos claves que el mínimo: pedir prestado o fusionar. */
template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::fixUnderflow(Page* parent, size_t i) {
    Page* c = parent->child(i);
    if (!c->isUnderflow()) return;
    if (i > 0 && parent->child(i - 1)->size() > c->minKeys())
        parent->borrowFromLeft(i);
    else if (i < parent->size() && parent->child(i + 1)->size() > c->minKeys())
        parent->borrowFromRight(i);
    else
        parent->mergeChildren(i > 0 ? i - 1 : i);
}

// ------------------------------- Consultas ----------------------------------

template <typename Traits, template <typename> typename... Mixins>
auto BaseBTree<Traits, Mixins...>::find(const value_type& value) const -> const Node* {
    std::lock_guard lock(m_mutex);
    const Page* page = m_pRoot;
    while (page) {
        size_t i = page->findPlace(value, Compare());
        if (i < page->size() && equal(page->key(i).getValue(), value))
            return &page->key(i);
        page = page->child(i);
    }
    return nullptr;
}

template <typename Traits, template <typename> typename... Mixins>
size_t BaseBTree<Traits, Mixins...>::height() const {
    std::lock_guard lock(m_mutex);
    size_t h = 0;
    for (const Page* page = m_pRoot; page && !page->empty(); page = page->child(0))
        ++h;
    return h;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::rebuild() {
    std::lock_guard lock(m_mutex);
    Vector<VectorAscTraits<value_type>> tmp;
    for (const auto& node : *this)
        tmp.push_back(node.getValue(), node.getRef());
    clear();
    for (size_t i = 0; i < tmp.size(); ++i)
        push_back(tmp[i].getValue(), tmp[i].getRef());
}

// ------------------------------- Impresión ----------------------------------

template <typename Traits, template <typename> typename... Mixins>
std::ostream& BaseBTree<Traits, Mixins...>::print_tree(std::ostream& os) const {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot || m_pRoot->empty()) return os << "(vacío)\n";
    printPage(os, m_pRoot, "", true, true);
    return os;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::printPage(std::ostream& os, const Page* page,
                                             const std::string& prefix, bool last, bool root) const {
    os << prefix << (root ? "" : (last ? "└── " : "├── ")) << "[";
    for (size_t i = 0; i < page->size(); ++i)
        os << (i ? " " : "") << page->key(i).getValue();
    os << "]\n";
    if (page->isLeaf()) return;
    std::string next = root ? "" : prefix + (last ? "    " : "│   ");
    for (size_t i = 0; i <= page->size(); ++i)
        printPage(os, page->child(i), next, i == page->size(), false);
}

#endif // __B_TREE_H__
