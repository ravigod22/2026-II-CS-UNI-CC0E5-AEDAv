/**
 * @file b_plus_tree.h
 * @ingroup trees
 * @brief Árbol B+ genérico y thread-safe.
 *
 * Los `(clave, ref)` viven solo en las hojas, enlazadas con `next()`.
 * Las páginas internas guardan copias de claves para guiar la búsqueda.
 * Orden `m`: máximo `m - 1` claves por página y mínimo `(m + 1) / 2 - 1` (salvo la raíz).
 * Claves únicas.
 */

#ifndef __B_PLUS_TREE_H__
#define __B_PLUS_TREE_H__
#include <ostream>
#include <string>
#include <utility>
#include "../core/general_container.h"
#include "../core/mixins.h"
#include "../vector.h"
#include "b_tree_page.h"

/** @brief Iterador en orden: recorre las hojas con `next()`. */
template <typename T>
class BPlusTreeIterator : public GeneralIterator<BPlusTreeIterator<T>, GeneralNode<T>> {
public:
    using Parent = GeneralIterator<BPlusTreeIterator<T>, GeneralNode<T>>;
    using Page   = BTreePage<T>;
    using Parent::m_ptr;
private:
    Page*  m_page  = nullptr;
    size_t m_index = 0;

    /** @brief Apunta `m_ptr` a la clave actual. */
    void update() {
        m_ptr = m_page ? &m_page->key(m_index) : nullptr;
    }
public:
    /** @brief Iterador al primer elemento de `root`. */
    BPlusTreeIterator(Page* root = nullptr) : Parent(nullptr) {
        if (root && !root->empty()) {
            while (!root->isLeaf()) root = root->child(0);
            m_page = root;
        }
        update();
    }

    /** @brief Avanza en la hoja o pasa a la siguiente hoja. */
    BPlusTreeIterator& operator++() {
        if (!m_page) return *this;
        if (m_index + 1 < m_page->size()) {
            ++m_index;
        } else {
            m_page  = m_page->next();
            m_index = 0;
        }
        update();
        return *this;
    }
};

template <typename T>
struct BPlusTreeTraits {
    using Node            = GeneralNode<T>;
    using ForwardIterator = BPlusTreeIterator<T>;
};

template <typename T>
struct BPlusTreeAscTraits : public AscendingTraits<T>, public BPlusTreeTraits<T> {};

template <typename T>
struct BPlusTreeDescTraits : public DescendingTraits<T>, public BPlusTreeTraits<T> {};

template <typename Traits, template <typename> typename... Mixins>
class BaseBPlusTree;

/** @brief Árbol B+ con sus mixins. */
template <typename Traits>
using BPlusTree = BaseBPlusTree<Traits, Callable, Applicable, Searchable, Printable, Readable>;

/**
 * @brief Árbol B+ ordenado según `Traits::Compare`.
 * @tparam Traits `BPlusTreeAscTraits` o `BPlusTreeDescTraits`.
 * @tparam Mixins Mixins del contenedor.
 */
template <typename Traits, template <typename> typename... Mixins>
class BaseBPlusTree : public GeneralContainer<Traits, Mixins...> {
public:
    using MySelf  = BaseBPlusTree;
    using Parent  = GeneralContainer<Traits, Mixins...>;
    using typename Parent::value_type;
    using typename Parent::Node;
    using typename Parent::ForwardIterator;
    using Compare = typename Traits::Compare;
    using Page    = BTreePage<value_type>;
protected:
    using Parent::m_mutex;
    size_t m_order = 3;
    size_t m_count = 0;
    Page*  m_pRoot = nullptr;

    static bool equal(const value_type& a, const value_type& b) {
        return !Compare()(a, b) && !Compare()(b, a);
    }

    /** @brief Máximo de claves: `m - 1`. */
    size_t maxKeys() const { return m_order - 1; }
    /** @brief Mínimo de claves: `(m + 1) / 2 - 1`. */
    size_t minKeys() const { return (m_order + 1) / 2 - 1; }

    /** @brief Hoja donde está o estaría `value`. */
    Page* findLeaf(const value_type& value) const;
    bool insert(Page* page, const value_type& value, Ref ref);
    bool remove(Page* page, const value_type& value);
    /** @brief Arregla un hijo con pocas claves (borrow o merge). */
    void fixUnderflow(Page* parent, size_t i);
    void printPage(std::ostream& os, const Page* page, const std::string& prefix, bool last, bool root) const;

public:
    BaseBPlusTree(size_t order = 3) : m_order(order < 3 ? 3 : order) {}
    BaseBPlusTree(const BaseBPlusTree& other) : m_order(other.m_order) { this->copy_from(other); }
    BaseBPlusTree(BaseBPlusTree&& other) noexcept : m_order(other.m_order) { *this = std::move(other); }
    virtual ~BaseBPlusTree() { clear(); }

    BaseBPlusTree& operator=(const BaseBPlusTree& other) {
        if (this != &other) {
            m_order = other.m_order;
            this->copy_from(other);
        }
        return *this;
    }
    BaseBPlusTree& operator=(BaseBPlusTree&& other) noexcept {
        this->move_from(other, [&] {
            m_order = other.m_order;
            m_count = std::exchange(other.m_count, 0);
            m_pRoot = std::exchange(other.m_pRoot, nullptr);
        });
        return *this;
    }

    /** @brief Inserta `(value, ref)`; ignora claves repetidas. */
    void push_back(const value_type& value, Ref ref = 0) override;
    /**
     * @brief Elimina `value` de su hoja; si queda con pocas claves, pide prestado o fusiona.
     * @param value Clave a eliminar.
     * @return `true` si existía y se eliminó; `false` si no estaba.
     */
    bool remove(const value_type& value);
    /**
     * @brief Busca `value` bajando hasta su hoja.
     * @param value Clave a buscar.
     * @param[out] ref Recibe la referencia de la clave; no se toca si no existe.
     * @return `true` si la encontró.
     */
    bool find(const value_type& value, Ref& ref) const;
    bool contains(const value_type& value) const { Ref ref; return find(value, ref); }

    /**
     * @brief Llama `func(nodo, args...)` por cada clave entre `from` y `to` (ambas incluidas).
     *
     * Baja una sola vez hasta la hoja de `from` y avanza por `next()` hasta pasar `to`:
     * cuesta altura + k (k = claves del rango), sin visitar el resto del árbol.
     * @tparam Func Función que recibe `(Node&, args...)`.
     * @tparam Args Tipos de los argumentos extra.
     * @param from Inicio del rango; no necesita existir en el árbol.
     * @param to Fin del rango; no necesita existir en el árbol.
     * @param func Se llama una vez por clave, en el orden del árbol.
     * @param args Argumentos extra para `func` (por ejemplo, `cout`).
     * @pre `from` va antes que `to` en el orden del árbol (en descendente: `range(60, 25)`);
     *      si no, devuelve 0.
     * @return Cantidad de claves visitadas.
     */
    template <typename Func, typename... Args>
    size_t range(const value_type& from, const value_type& to, Func func, Args&&... args) const;

    /** @brief Vacía el árbol. */
    void clear() override {
        std::lock_guard lock(m_mutex);
        delete m_pRoot;
        m_pRoot = nullptr;
        m_count = 0;
    }
    /** @brief Reordena el árbol tras `ApplyFunction`. */
    void rebuild() override;

    size_t size()  const { std::lock_guard lock(m_mutex); return m_count; }
    size_t order() const { return m_order; }
    /** @brief Número de niveles. */
    size_t height() const;

    /** @brief Dibuja las páginas del árbol y la lista de hojas. */
    std::ostream& print_tree(std::ostream& os) const;

    ForwardIterator begin() const override { return ForwardIterator(m_pRoot); }
    ForwardIterator end()   const override { return ForwardIterator(nullptr); }
};

template <typename Traits, template <typename> typename... Mixins>
void BaseBPlusTree<Traits, Mixins...>::push_back(const value_type& value, Ref ref) {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot) m_pRoot = new Page(m_order);
    if (!insert(m_pRoot, value, ref)) return;
    ++m_count;
    if (m_pRoot->size() > maxKeys()) {
        Page* newRoot = new Page(m_order);
        newRoot->setChild(0, m_pRoot);
        if (m_pRoot->isLeaf()) newRoot->splitLeaf(0);
        else                   newRoot->split(0);
        m_pRoot = newRoot;
    }
}

template <typename Traits, template <typename> typename... Mixins>
bool BaseBPlusTree<Traits, Mixins...>::insert(Page* page, const value_type& value, Ref ref) {
    if (page->isLeaf()) {
        size_t i = page->findPlace(value, Compare());
        if (i < page->size() && equal(page->key(i).getValue(), value))
            return false;
        page->insert(i, Node(value, ref));
        return true;
    }
    size_t i = page->upperPlace(value, Compare());
    Page* child = page->child(i);
    if (!insert(child, value, ref)) return false;
    if (child->size() > maxKeys()) {
        if (child->isLeaf()) page->splitLeaf(i);
        else                 page->split(i);
    }
    return true;
}

template <typename Traits, template <typename> typename... Mixins>
bool BaseBPlusTree<Traits, Mixins...>::remove(const value_type& value) {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot || !remove(m_pRoot, value)) return false;
    --m_count;
    if (m_pRoot->empty()) {
        Page* old = m_pRoot;
        m_pRoot = old->child(0);
        if (m_pRoot) m_pRoot->setParent(nullptr);
        old->setChild(0, nullptr);
        delete old;
    }
    return true;
}

template <typename Traits, template <typename> typename... Mixins>
bool BaseBPlusTree<Traits, Mixins...>::remove(Page* page, const value_type& value) {
    if (page->isLeaf()) {
        size_t i = page->findPlace(value, Compare());
        if (i >= page->size() || !equal(page->key(i).getValue(), value))
            return false;
        page->remove(i);
        return true;
    }
    size_t i = page->upperPlace(value, Compare());
    if (!remove(page->child(i), value)) return false;
    fixUnderflow(page, i);
    return true;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBPlusTree<Traits, Mixins...>::fixUnderflow(Page* parent, size_t i) {
    Page* c = parent->child(i);
    if (c->size() >= minKeys()) return;
    bool leaf = c->isLeaf();
    if (i > 0 && parent->child(i - 1)->size() > minKeys()) {
        if (leaf) parent->borrowLeftLeaf(i);
        else      parent->borrowLeft(i);
    } else if (i < parent->size() && parent->child(i + 1)->size() > minKeys()) {
        if (leaf) parent->borrowRightLeaf(i);
        else      parent->borrowRight(i);
    } else {
        size_t j = i > 0 ? i - 1 : i;
        if (leaf) parent->mergeLeaves(j);
        else      parent->merge(j);
    }
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBPlusTree<Traits, Mixins...>::findLeaf(const value_type& value) const -> Page* {
    Page* page = m_pRoot;
    while (page && !page->isLeaf())
        page = page->child(page->upperPlace(value, Compare()));
    return page;
}

template <typename Traits, template <typename> typename... Mixins>
bool BaseBPlusTree<Traits, Mixins...>::find(const value_type& value, Ref& ref) const {
    std::lock_guard lock(m_mutex);
    Page* leaf = findLeaf(value);
    if (!leaf) return false;
    size_t i = leaf->findPlace(value, Compare());
    if (i < leaf->size() && equal(leaf->key(i).getValue(), value)) {
        ref = leaf->key(i).getRef();
        return true;
    }
    return false;
}

template <typename Traits, template <typename> typename... Mixins>
template <typename Func, typename... Args>
size_t BaseBPlusTree<Traits, Mixins...>::range(const value_type& from, const value_type& to,
                                               Func func, Args&&... args) const {
    std::lock_guard lock(m_mutex);
    size_t count = 0;
    Page* leaf = findLeaf(from);
    if (!leaf) return 0;
    size_t i = leaf->findPlace(from, Compare());   // primera clave >= from
    while (leaf) {
        for (; i < leaf->size(); ++i) {
            if (Compare()(to, leaf->key(i).getValue())) return count;   // se pasó de `to`
            func(leaf->key(i), args...);
            ++count;
        }
        leaf = leaf->next();   // siguiente hoja, sin subir
        i = 0;
    }
    return count;
}

template <typename Traits, template <typename> typename... Mixins>
size_t BaseBPlusTree<Traits, Mixins...>::height() const {
    std::lock_guard lock(m_mutex);
    size_t h = 0;
    for (const Page* page = m_pRoot; page && !page->empty(); page = page->child(0))
        ++h;
    return h;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBPlusTree<Traits, Mixins...>::rebuild() {
    std::lock_guard lock(m_mutex);
    Vector<VectorAscTraits<value_type>> tmp;
    for (const auto& node : *this)
        tmp.push_back(node.getValue(), node.getRef());
    clear();
    for (size_t i = 0; i < tmp.size(); ++i)
        push_back(tmp[i].getValue(), tmp[i].getRef());
}

template <typename Traits, template <typename> typename... Mixins>
std::ostream& BaseBPlusTree<Traits, Mixins...>::print_tree(std::ostream& os) const {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot || m_pRoot->empty()) return os << "(vacío)\n";
    printPage(os, m_pRoot, "", true, true);
    const Page* first = m_pRoot;
    while (!first->isLeaf()) first = first->child(0);
    os << "Hojas: ";
    for (const Page* leaf = first; leaf; leaf = leaf->next()) {
        os << "[";
        for (size_t i = 0; i < leaf->size(); ++i)
            os << (i ? " " : "") << leaf->key(i).getValue();
        os << "]" << (leaf->next() ? " -> " : "\n");
    }
    return os;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBPlusTree<Traits, Mixins...>::printPage(std::ostream& os, const Page* page,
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

#endif // __B_PLUS_TREE_H__
