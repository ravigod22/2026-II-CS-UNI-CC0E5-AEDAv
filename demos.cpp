/**
 * @file demos.cpp
 * @ingroup demos
 * @brief Implementación de las funciones de demostración declaradas en `demos.h`.
 */

#include <filesystem>
#include <iostream>
#include <ostream>
#include <fstream> // ofstream para escribir en archivo
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <map>
#include "containers/vector.h"
#include "containers/lists/linked_list.h"
#include "containers/lists/double_linked_list.h"
#include "containers/lists/circular_linked_list.h"
#include "containers/lists/circular_double_linked_list.h"
#include "containers/trees/heap.h"
#include "containers/trees/binary_tree.h"
#include "containers/trees/avl_tree.h"
#include "containers/hash_table.h"
#include "containers/trees/merkle_tree.h"
#include "containers/trees/b_tree.h"
#include "utilities/print_colored.h"
#include "utilities/gotoxy.h"
#include "utilities/render.h"
#include "utilities/layouts.h"
#include "demos.h"
using namespace std;

filesystem::path OUTPUT_DIR_PATH = "output";

void init_directories() {
    try {
        if (filesystem::create_directories(OUTPUT_DIR_PATH)) {
            cout << "Carpeta" << OUTPUT_DIR_PATH << " creada exitosamente.\n";
        }
    } catch (const filesystem::filesystem_error& e) {
        cout << "Error del sistema de archivos: " << e.what() << endl;
    }
}

void AddOne(GeneralNode<TX> &node) {
    node.value() += 1;
}

template <typename T>
void AddX(GeneralNode<T> &node, T x) {
    node.value() += x;
}

void Square(GeneralNode<TX> &node) {
    node.value() *= node.value();
}

template <typename T>
void ModX(GeneralNode<T> &node, T x) {
    node.value() %= x;
}

// Predicado generico para FirstThat/call: true si el valor del nodo es
// mayor que 'threshold'. Generico en Node y T para servir tanto a
// Vector<VectorAscTraits<TX>> (int) como a Vector<VectorAscTraits<string>>.
template <typename Node, typename T>
bool IsGreaterThan(Node &node, T threshold) {
    return node.getValue() > threshold;
}

template <typename Node, typename T>
bool IsEqualTo(Node &node, T target) {
    return node.getValue() == target;
}

template <typename Node>
void PrintNode(Node &node, ostream &os) {
    os << node << " ";
}
const TX NThreads = 5;

// Inserta secuencialmente cada pareja (valor, ref) de 'values' en el
// Container, una por una. La insercion concurrente queda aislada en
// DemoRaceCondition(), que es donde se estudia esa problematica.
template <typename Container>
void InsertElements(Container &container,
                     const vector<pair<typename Container::value_type, Ref>> &values) {
    for (const auto &v : values)
        container.push_back(v.first, v.second);
}

template <typename Container>
void TestContainer(Container &container,
                    const vector<pair<typename Container::value_type, Ref>> &values,
                    const string &filename) {
    init_directories();
    InsertElements(container, values);

    // Impresion usando operador de inserción
    cout << "Container using operator<<: ";
    cout << container;
    cout << endl;

    // Escritura hacia un archivo, en modo append para acumular cada estado
    // (el archivo se deja vacio una vez al inicio, ver DemoVector)
    std::filesystem::path file_path = OUTPUT_DIR_PATH / filename;
    ofstream of(file_path, ios::app);
    of << container;
    of << endl;
    of.close();

    // Escritura en pantalla usando cout directamente (operator<<)
    cout << "Container using cout directly: ";
    cout << container << endl;
}

// Prueba los recorridos del Container hacia adelante (begin/end) y hacia
// atras (rbegin/rend) solamente, imprimiendo los elementos en cada sentido.
template <typename Container>
void TestTraversal(Container &container, const typename Container::value_type &threshold) {
    using Node      = typename Container::Node;
    using ValueType = typename Container::value_type;

    cout << "Forward traversal:  [";
    container.call(PrintNode<Node>, cout);
    cout << "]" << endl;

    cout << "Backward traversal: [";
    container.rcall(PrintNode<Node>, cout);
    cout << "]" << endl;

    cout << "Vista invertida (operator<<): " << container.reversed() << endl;

    Node &found = container.FirstThat(IsGreaterThan<Node, ValueType>, threshold);
    cout << "FirstThat (primer valor > " << threshold << "): " << found << endl;

    Node &rev_found = container.reversed().FirstThat(IsGreaterThan<Node, ValueType>, threshold);
    cout << "reversed().FirstThat (ultimo valor > " << threshold << "): " << rev_found << endl;
}

// Prueba los recorridos hacia únicamente hacia adelante, especialmente para una LinkedList
template <typename Container>
void TestForwardTraversal(Container &container, const typename Container::value_type &threshold) {
    using Node      = typename Container::Node;
    using ValueType = typename Container::value_type;

    cout << "Probar call con std::cout";
    container.call(PrintNode<Node>, cout);
    cout << endl;

    cout << "Probar iterador crudo para impresión:";
    for (auto &&node : container)
        cout << node << " ";
    cout << endl;

    Node &found = container.FirstThat(IsGreaterThan<Node, ValueType>, threshold);
    cout << "FirstThat (primer valor > " << threshold << "): " << found << endl;
}

void DemoVector() {
    cout << styled(" █ Pruebas del contenedor Vector ").pure_black().bg_bright_yellow() << "\n\n";
    // Dejamos los archivos vacios para que TestContainer acumule (append)
    // el estado del container tras cada paso
    ofstream("vector.txt", ios::trunc).close();

    // Cada elemento es una pareja (valor, ref) que e guarda en un Node;
    // el constructor initializer_list arma el Vector inicial de una vez
    Vector<VectorAscTraits<TX>> vec({{0, 10}, {1, 11}, {2, 12}, {3, 13}, {4, 14}});
    TestContainer(vec, {{5, 15}, {6, 16}, {7, 17}, {8, 18}, {9, 19}}, "vector.txt");
    TestTraversal(vec, 5);

    ofstream("vector_str.txt", ios::trunc).close();
    Vector<VectorAscTraits<string>> strVec;
    TestContainer(strVec, {{"Hello", 1}, {"World", 2}}, "vector_str.txt");
    TestTraversal(strVec, "Hello");
}


// Callable
template <typename V, typename PrinterType>
concept IsCallableWith = requires(const V& v, PrinterType p) { v.call(p, std::cout); };
// Searchable
template <typename V, typename PredType, typename KeyType>
concept IsSearchableWith = requires(const V& v, PredType pred, const KeyType& key) { v.FirstThat(pred, key); };
// Applicable
template <typename V, typename MapperFunc>
concept IsApplicableWith = requires(V& v, MapperFunc f) { v.ApplyFunction(f); };
// Printable
template <typename V>
concept IsPrintable = requires(std::ostream& os, const V& v) { os << v; };

void TestCustomVector() {
    BaseVector<VectorAscTraits<TX>, Callable, Applicable, Searchable, Reversible> 
        vec({{0, 10}, {1, 11}, {2, 12}, {3, 13}, {4, 14}});
    auto rev = vec.reversed();
    using RevView = decltype(rev);
    using Node    = typename RevView::Node;

    cout << "Si a continuación no hay mensajes de error, "
         << "el contenedor ajustó sus mixins a lo pedido por el cliente." << endl;

    // Validamos Callable
    static_assert(
        IsCallableWith<RevView, decltype(&PrintNode<Node>)>,
        "Test Fallido: RevView debería ser Callable."
    );

    // Validamos Searchable
    static_assert(
        IsSearchableWith<RevView, decltype(&IsGreaterThan<Node, TX>), TX>,
        "Test Fallido: RevView debería ser Searchable con claves TX."
    );

    // Verificamos que Applicable y Printable fallan exitosamente
    static_assert(
        !IsApplicableWith<RevView, decltype(&AddOne)>,
        "Test Fallido: RevView NO debería permitir ApplyFunction."
    );
    static_assert(
        !IsPrintable<RevView>,
        "Test Fallido: RevView NO debería conservar el comportamiento Printable."
    );
}


void DemoCustomContainer() {
    TestCustomVector();
}

// Insertamos muchos elementos (generados en un loop, no a mano)
// concurrentemente y comparamos cuantos deberian haber entrado contra
// cuantos entraron realmente. Si push_back no estuviera sincronizado
// (sin el mutex/lock_guard actual) esto perderia inserciones o crashearia;
// con el mutex protegiendo push_back/resize, deberia dar siempre 0 perdidas.
void DemoRaceCondition() {
    const size_t N = 200000;

    vector<pair<TX, Ref>> values(N);
    for (size_t i = 0; i < N; ++i)
        values[i] = {static_cast<TX>(i), static_cast<Ref>(i)};

    Vector<VectorAscTraits<TX>> vec;

    // Insercion concurrente: NThreads workers insertando en paralelo sobre
    // el mismo Vector, cada uno con un subconjunto entrelazado (stride)
    size_t n = values.size();
    vector<thread> workers;
    for (size_t t = 0; t < NThreads; ++t) {
        workers.emplace_back([&vec, &values, n, t](){
            for (size_t i = t; i < n; i += NThreads)
                vec.push_back(values[i].first, values[i].second);
        });
    }
    for (auto &worker : workers)
        worker.join();

    TXX expectedSum = 0;
    for (auto &v : values) expectedSum += v.first;

    TXX actualSum = 0;
    for (size_t i = 0; i < vec.size(); ++i) actualSum += vec[i].getValue();

    cout << "DemoRaceCondition: se esperaban " << N << " elementos, "
         << "el Vector quedo con " << vec.size() << endl;
    cout << "  suma esperada = " << expectedSum
         << ", suma obtenida = " << actualSum << endl;

    if (vec.size() != N || actualSum != expectedSum)
        cout << "  *** Race condition detectada: se perdieron inserciones (push_back / resize sin sincronizar) ***" << endl;
    else
        cout << "  No se perdio ningun elemento: el mutex de push_back/resize "
             << "sincroniza correctamente las inserciones concurrentes" << endl;
}

template <typename Container>
void TestLinkedList(Container &list, const string &filename) {
    init_directories();
    std::filesystem::path file_path = OUTPUT_DIR_PATH / filename;
    ofstream(file_path, ios::trunc).close();

    // Pruebas de push_back
    TestContainer(list, {{5, 15}, {1, 11}, {8, 18}, {3, 13}}, filename);
    TestForwardTraversal(list, 5);

    InsertElements(list, {{0, 10}, {1, 11}, {2, 12}, {3, 13}, {4, 14}});

    // Pruebas de insert
    list.insert(4, 12);
    list.insert(11, 20);
    list.insert(7, 6);
    cout << "Lista luego de hacer 3 inserts: " << list << endl;

    // Prueba de ApplyFunction
    list.ApplyFunction(AddOne);
    cout << "Lista tras usar AddOne a sus elementos: " << list << endl;
    list.ApplyFunction(AddX<TX>, TX(10));
    cout << "Lista tras usar AddX(10) a sus elementos: " << list << endl;

    // Prueba de clear
    list.clear();
    cout << "Lista luego de usar clear: " << list << endl;
    list.push_back(10, 2);
    cout << "Lista luego de un nuevo push_back: " << list << endl;

    // Prueba de lectura y asignacion (operator=)
    Container new_list;
    ifstream in(file_path);
    in >> new_list;
    in.close();
    cout << "Lista leida desde archivo: " << new_list << endl;
    TestForwardTraversal(new_list, 5);

    list = new_list;
}

template <typename DoubleContainer>
void TestDoubleLinkedListSpecifics(DoubleContainer &list) {
    TestTraversal(list, 5);

    list.clear();
    list.insert(5, 50);
    list.insert(1, 10);
    list.insert(9, 90);
    list.insert(6, 60);
    cout << "Lista tras inserts en cabeza, cola y medio: " << list << endl;
    TestTraversal(list, 5);
}

void DemoLinkedList()
{
    cout << "\n";
    cout << styled(" █ Pruebas para LinkedList ").pure_black().bg_bright_yellow() << "\n\n";
    LinkedList<LinkedListAscTraits<TX>> list;
    TestLinkedList(list, "linked_list.txt");

    cout << "\n";
    cout << styled(" █ Pruebas para DoubleLinkedList ").pure_black().bg_bright_yellow() << "\n\n";
    DoubleLinkedList<DoubleLinkedListAscTraits<TX>> dlist;
    TestLinkedList(dlist, "double_linked_list.txt");
    TestDoubleLinkedListSpecifics(dlist);

    cout << "\n";
    cout << styled(" █ Pruebas para CircularLinkedList ").pure_black().bg_bright_yellow() << "\n\n";
    CircularLinkedList<LinkedListAscTraits<TX>> clist;
    TestLinkedList(clist, "circular_linked_list.txt");

    cout << styled(" ◉ Diagrama de Lista Enlazada Circular (Personalizado con Lambda y Color): ").pure_black().bg_bright_cyan() << "\n";
    istringstream ss("[(51,15),(1,11),(8,18),(3,13),(45,16),(71,1),(28,8),(32,3),(15,5),(51,15),(1,11),(8,18),(15,5),(10,21),(81,28),(13,23)]");
    ss >> clist;
    clist.draw(
        CircularListLayout{[](const auto& node) {
            auto val = node.getValue();
            if (val > 50) {
                return styled(val).bright_red().bold().str();
            } else if (val % 2 == 0) {
                return styled(val).bright_green().bold().str();
            } else {
                return styled(val).bright_yellow().str();
            }
        }},
        ConsoleGraphRenderer(cout)
    );
    cout << endl;

    cout << "\n";
    cout << styled(" █ Pruebas para CircularDoubleLinkedList ").pure_black().bg_bright_yellow() << "\n\n";
    CircularDoubleLinkedList<DoubleLinkedListAscTraits<TX>> cdlist;
    TestLinkedList(cdlist, "circular_double_linked_list.txt");
    TestDoubleLinkedListSpecifics(cdlist);

    cout << styled(" ◉ Diagrama de Lista Circular Doblemente Enlazada (Truecolor RGB / Cyan): ").pure_black().bg_bright_cyan() << "\n";
    cdlist.draw(
        CircularListLayout{[](const auto& node) {
            auto val = node.getValue();
            return styled(val).rgb(0, 220, 255).bold().str();
        }},
        ConsoleGraphRenderer(cout)
    );
    cout << endl;
}

template <typename Heap>
void InitHeap(Heap &heap) {
    heap.push(50, 5);
    heap.push(20, 2);
    heap.push(80, 8);
    heap.push(10, 1);
    heap.push(30, 3);
    heap.push(70, 7);
    cout << "Tras inserciones: " << heap << endl;
}

template <typename Heap>
void ExtractHeap(Heap &heap) {
    cout << "Tras extracción: ";
    while (!heap.empty()) {
        auto node = heap.pop();
        cout << node.getValue() << " ";
    }
    cout << endl;
}

template <typename Heap>
void TestHeap(Heap& heap) {
    InitHeap(heap);
    ExtractHeap(heap);
    InitHeap(heap);
    heap.ApplyFunction(AddOne);
    cout << "Tras aplicar AddOne: " << heap << endl;
    TX m = 13;
    heap.ApplyFunction(ModX<TX>, TX(m));
    cout << "Tras aplicar mod " << m << ": " << heap << endl;
    ExtractHeap(heap);
    cout << endl;
}

void DemoHeap() {
    cout << "\n";
    cout << styled(" █ Pruebas para MinHeap ").pure_black().bg_bright_yellow() << "\n\n";
    MinHeap minHeap;
    TestHeap(minHeap);

    cout << "\n";
    cout << styled(" █ Pruebas para MaxHeap ").pure_black().bg_bright_yellow() << "\n\n";
    MaxHeap maxHeap;
    TestHeap(maxHeap);
}

// Función que calcula un color pseudo-aleatorio consistente basado en operaciones modulares sobre el valor del nodo
template <typename T>
std::string get_modular_node_color(const T& val) {
    static const Color palette[] = {
        Color::BrightRed,
        Color::BrightGreen,
        Color::BrightYellow,
        Color::BrightBlue,
        Color::BrightMagenta,
        Color::BrightCyan,
        Color::Cyan,
        Color::Green
    };
    constexpr size_t N = sizeof(palette) / sizeof(palette[0]);
    size_t idx = static_cast<size_t>(((val * 5 + 3) % N + N) % N);
    return styled(val).add(palette[idx]).bold().str();
}

// contenedor instanciado como tipo concreto
template < typename TreeContainer >
void TestBinaryTreeGeneral(TreeContainer &tree, const string &filename) {
    init_directories();
    std::filesystem::path file_path = OUTPUT_DIR_PATH / filename;
    ofstream(file_path, ios::trunc).close();

    using ValueType = typename TreeContainer::value_type;


    // Pruebas de insercion y persistencia
    TestContainer(tree, 
        {
            {50, 5},  {20, 2},  {80, 8},  {10, 1},   {30, 3},  {70, 7},  {90, 9},
            {55, 10}, {25, 12}, {85, 18}, {100, 14}, {35, 13}, {75, 17}, {95, 19},
            {43, 20}, {33, 22}, {73, 28}, {93, 24},  {83, 23}, {71, 27}, {63, 29},
            {96, 30}
        }, 
        filename);

    cout << styled(" ◉ Diagrama de árbol (Disposición Vertical con Roles Semánticos / CSS): ").pure_black().bg_bright_cyan() << "\n";
    std::cout << "(Altura: " << tree.height() << ")" << std::endl;
    tree.draw(
        VerticalTreeLayout{[](const auto& node, TreeRole role) {
            auto val = node.getValue();
            switch (role) {
                case TreeRole::Root:  return styled(val).bright_magenta().bold().underline().str();
                case TreeRole::Leaf:  return styled(val).bright_yellow().bold().str();
                case TreeRole::Left:  return styled(val).bright_cyan().str();
                case TreeRole::Right: return styled(val).bright_green().str();
            }
            return styled(val).str();
        }},
        ConsoleGraphRenderer(cout)
    );
    std::cout << std::endl;

    cout << styled(" ◉ Diagrama de árbol (Disposición Horizontal - Dirigida): ").pure_black().bg_bright_cyan() << "\n";
    tree.draw(HorizontalTreeLayout{true}, ConsoleGraphRenderer(cout));
    std::cout << std::endl;

    cout << styled(" ◉ Diagrama de árbol (Disposición Horizontal - No dirigida): ").pure_black().bg_bright_cyan() << "\n";
    tree.draw(HorizontalTreeLayout{false}, ConsoleGraphRenderer(cout));
    std::cout << std::endl;

    // in-order
    TestTraversal(tree, 50);

    // Pruebas de eliminacion (hoja, 1 hijo, 2 hijos / raiz)
    using Node = typename TreeContainer::Node;
    vector<ValueType> to_remove = {10, 55, 20, 80, 50};
    for (const auto &val : to_remove) {
        Node &target_node = tree.FirstThat(IsEqualTo<Node, ValueType>, val);
        tree.remove(&target_node);
        string s = "Arbol tras remove(" + std::to_string(val) + "): ";
        cout << styled(" ◉ " + s).pure_black().bg_bright_red() << "\n";
        std::cout << tree << endl;
        cout << styled(" ◉ Diagrama de árbol tras eliminaciones (Colores Modulares): ").pure_black().bg_bright_red() << "\n";
        std::cout << "(Altura: " << tree.height() << ")" << std::endl;
        tree.draw(
            VerticalTreeLayout{[](const auto& node) {
                return get_modular_node_color(node.getValue());
            }},
            ConsoleGraphRenderer(cout)
        );
        std::cout << std::endl;
    }


    tree.ApplyFunction(AddOne);
    cout << "Arbol tras usar AddOne: " << tree << endl;
    tree.ApplyFunction(AddX< ValueType >, ValueType(10));
    cout << "Arbol tras usar AddX(10): " << tree << endl;

    tree.clear();
    cout << "Arbol luego de usar clear: " << tree << endl;

    // lectura
    TreeContainer new_tree;
    ifstream in(file_path);
    in >> new_tree;
    in.close();
    cout << "Arbol leido desde archivo: " << new_tree << endl;

    tree = new_tree;
    cout << "Arbol tras operator=: " << tree << endl;
}

template < Order Order, typename Tree >
void TestOneOrderTour(const Tree &tree) {
    cout << "- Ascendente:  " << tree.template traverse<Order, Direction::Asc>()  << endl;
    cout << "- Descendente: " << tree.template traverse<Order, Direction::Desc>() << endl;
}

template < template < typename > class BinaryTree >
void TestAllTours() {
    PrintColored(cout, "Probar los 14 recorridos posibles:", Color::Green);
    
    // Instanciamos un unico arbol y consultamos sus 14 vistas en O(1)
    using DefaultTree = BinaryTree<BinaryTreeAscTraits<TX>>;
    using Node        = typename DefaultTree::Node;
    DefaultTree tree;

    vector< pair< typename DefaultTree::value_type, Ref > > values = {
        {50, 5}, {20, 2}, {80, 8}, {10, 1}, {30, 3}, {70, 7}, {90, 9}
    };

    InsertElements(tree, values);
    cout << "(Altura: " << tree.height() << ")" << std::endl;
    tree.draw(VerticalTreeLayout{}, ConsoleGraphRenderer(cout));
    cout << endl;

    cout << "Recorrido in-order:" << endl;
    TestOneOrderTour<Order::InOrder>(tree);
    
    cout << "Recorrido pre-order:" << endl;
    TestOneOrderTour< Order::PreOrder>(tree);

    cout << "Recorrido post-order:" << endl;
    TestOneOrderTour<Order::PostOrder>(tree);

    cout << "Recorrido pre-in-order:" << endl;
    TestOneOrderTour<Order::PreInOrder>(tree);
    
    cout << "Recorrido pre-post-order:" << endl;
    TestOneOrderTour<Order::PrePostOrder>(tree);

    cout << "Recorrido in-post-order:" << endl;
    TestOneOrderTour<Order::InPostOrder>(tree);

    cout << "Recorrido pre-in-post-order:" << endl;
    TestOneOrderTour<Order::PreInPostOrder>(tree);

    cout << "\nPruebas adicionales de Mixins (call y FirstThat) sobre vistas .traverse<>():" << endl;
    cout << "- PreOrder con .call(PrintNode): [";
    tree.template traverse< Order::PreOrder >().call(PrintNode< Node >, cout);
    cout << "]" << endl;

    Node &post_first = tree.template traverse< Order::PostOrder >().FirstThat(IsGreaterThan< Node, TX >, TX(25));
    cout << "- PostOrder .FirstThat(> 25): " << post_first << endl;

    Node &euler_desc_first = tree.template traverse< Order::PreInPostOrder, Direction::Desc >().FirstThat(IsEqualTo< Node, TX >, TX(70));
    cout << "- PreInPostOrder (Desc) .FirstThat(== 70): " << euler_desc_first << endl;
}

template < template < typename > class TreeContainer >
void TestBinaryTree(const string &filename = "tree_test.txt") {
    init_directories();
    std::filesystem::path file_path = OUTPUT_DIR_PATH / filename;
    // instanciación con traits por defecto
    TreeContainer< BinaryTreeAscTraits< TX > > tree;
    
    TestBinaryTreeGeneral(tree, filename);
    
    // prueba de recorridos parametrizando la plantilla
    TestAllTours< TreeContainer >();
}

void DemoBinaryTree() {
    cout << styled(" █ Pruebas para BinaryTree ").pure_black().bg_bright_yellow() << "\n\n";
    TestBinaryTree<BinaryTree>("binarytree_test.txt");
    cout << endl;
    
    cout << styled(" █ Pruebas para AVLTree ").pure_black().bg_bright_yellow() << "\n\n";
    TestBinaryTree<AVLTree>("avltree_test.txt");
}

void DemoHashTable() {
    cout << styled(" █ Pruebas para HashTable ").pure_black().bg_bright_yellow() << "\n\n";

    HashTable<HashTableTraits<std::string, TX>> htable;
    htable["a"] = 42;
    htable["b"] = 7;
    htable["c"] = 18;
    htable["la hermenéutica telúrica incáica"] = 9;

    cout << "HashTable usando operator<< (Printable):" << endl;
    cout << htable << endl << endl;

    cout << "Acceso con operator[]:" << endl;
    for (const auto& pair : htable) {
        auto key = pair.getValue().getKey();
        cout << "- Clave " << quoted(key) << ": " << htable[key] << endl;
    }
    cout << "Consultar si existe:" << endl;
    cout << "- contains('b'): " << (htable.contains("b") ? "true" : "false") << endl;
    cout << "- contains('z'): " << (htable.contains("z") ? "true" : "false") << endl << endl;

    // Prueba de persistencia (escritura en archivo y lectura con Readable)
    filesystem::path file_path = OUTPUT_DIR_PATH / "hashtable_test.txt";
    ofstream of(file_path , ios::trunc);
    of << htable << endl;
    of.close();

    HashTable<HashTableTraits<std::string, TX>> htable_restored;
    ifstream in(file_path );
    in >> htable_restored;
    in.close();

    PrintColored(cout, "HashTable leido desde archivo (Readable):", Color::Green);
    cout << htable_restored << endl;
    cout << "- Clave 'la hermenéutica telúrica incáica' restaurada: " 
         << htable_restored["la hermenéutica telúrica incáica"] << endl;
}

void DemoMerkleTree() {
    cout << "\n";
    cout << styled(" █ Pruebas para MerkleTree ").pure_black().bg_bright_yellow() << "\n\n";

    MerkleTree<> mtree;
    mtree.push_back("Tx0: Alice -> Bob 50 BTC", 0);
    mtree.push_back("Tx1: Bob -> Charlie 20 BTC", 1);
    mtree.push_back("Tx2: Charlie -> Dave 10 BTC", 2);
    mtree.push_back("Tx3: Dave -> Eve 5 BTC", 3);

    cout << "Cantidad de hojas: " << mtree.size() << endl;
    cout << "Altura del arbol:  " << mtree.height() << endl;
    cout << "Merkle Root Hash:  " << mtree.getRootHash() << endl << endl;

    cout << "Arbol Merkle usando operator<< (Printable - Recorrido In-Order):" << endl;
    cout << mtree << endl << endl;

    // Formateador inyectado por el cliente para pintar el árbol según sus roles semánticos
    auto merkle_painter = [](const std::string& text, MerkleRole role) {
        switch (role) {
            case MerkleRole::Root:      return styled(text.substr(0, 8)).bold().bright_green().str();
            case MerkleRole::Leaf:      return styled(text.substr(0, 8)).bold().bright_yellow().str();
            case MerkleRole::CloneLeaf: return styled(text.substr(0, 8)).dim().italic().str();
            case MerkleRole::Internal:  return styled(text.substr(0, 8)).dim().str();
            case MerkleRole::Data:      return styled("[" + text + "]").bright_cyan().str();
            case MerkleRole::CloneData: return styled("[" + text + " (copia)]").dim().italic().str();
        }
        return text;
    };

    cout << "Visualizacion del Merkle Tree (4 transacciones - Pintado por el Cliente):" << endl;
    mtree.draw(MerkleTreeLayout{merkle_painter}, ConsoleGraphRenderer(cout));
    cout << endl;

    // Recorrido Pre-Order mediante Euler Tour
    cout << "Recorrido Pre-Order sobre MerkleTree (.traverse<Order::PreOrder>()):" << endl;
    cout << "[";
    mtree.traverse<Order::PreOrder>().call([](const auto& node, ostream& os) {
        os << "(" << node.getValue() << ", ref=" << node.getRef() << ") ";
    }, cout);
    cout << "]" << endl << endl;

    // Generar y verificar Merkle Proof para la transacción 2
    size_t target_idx = 2;
    string target_tx = mtree.getData(target_idx);
    auto proof = mtree.getProof(target_idx);

    PrintColored(cout, "Generacion de Merkle Proof para hoja #" + to_string(target_idx) + ":", Color::Cyan);
    cout << "Dato original: " << quoted(target_tx) << endl;
    cout << "Hash de hoja:  " << mtree.getLeafHash(target_idx) << endl;
    cout << "Pasos en el camino de auditoria (audit path):" << endl;
    for (size_t i = 0; i < proof.size(); ++i) {
        cout << "  Nivel " << i + 1 << ": " << proof[i].getValue() << endl;
    }
    cout << endl;

    // Verificación con datos auténticos
    bool valid = MerkleTree<>::verify(target_tx, proof, mtree.getRootHash());
    cout << "Verificacion con dato autentico: ";
    if (valid) {
        PrintColored(cout, "VALIDA (Integridad confirmada)", Color::Green);
    } else {
        PrintColored(cout, "INVALIDA", Color::Red);
    }
    cout << endl;

    // Verificación con datos manipulados / alterados
    string forged_tx = "Tx2: Charlie -> Dave 9999 BTC";
    bool forged_valid = MerkleTree<>::verify(forged_tx, proof, mtree.getRootHash());
    cout << "Verificacion con dato falsificado (" << quoted(forged_tx) << "): ";
    if (!forged_valid) {
        PrintColored(cout, "RECHAZADA (Ataque detectado con exito)", Color::Green);
    } else {
        PrintColored(cout, "FALLO DE SEGURIDAD", Color::Red);
    }
    cout << endl;

    // Actualización de una hoja y verificación de cambio en la raíz
    string old_root = mtree.getRootHash();
    cout << "Actualizando hoja #" << target_idx << "..." << endl;
    mtree.update(target_idx, "Tx2: Charlie -> Dave 15 BTC");
    string new_root = mtree.getRootHash();
    cout << "Raiz anterior: " << old_root << endl;
    cout << "Nueva raiz:    " << new_root << endl;
    cout << "¿Raices distintas? " << (old_root != new_root ? "Si (Propagacion correcta)" : "No") << endl;

    cout << "\nVisualizacion tras actualizar hoja #2 (nueva raiz propagada - Pintado por el Cliente):" << endl;
    mtree.draw(MerkleTreeLayout{merkle_painter}, ConsoleGraphRenderer(cout));
    cout << endl;

    // La prueba anterior ya no debe ser válida para la nueva raíz
    bool old_proof_on_new_root = MerkleTree<>::verify(target_tx, proof, new_root);
    cout << "¿Prueba vieja valida en nueva raiz? " 
         << (old_proof_on_new_root ? "Si" : "No (Correcto, estado invalidado)") << endl << endl;

    // Prueba de número impar de transacciones (duplicación balanceada)
    PrintColored(cout, "Prueba con cantidad impar de transacciones (5 hojas):", Color::Cyan);
    mtree.push_back("Tx4: Eve -> Frank 1 BTC", 4);
    cout << "Cantidad de hojas: " << mtree.size() << endl;
    cout << "Altura del arbol:  " << mtree.height() << endl;
    cout << "Nueva Merkle Root: " << mtree.getRootHash() << endl;

    auto proof_odd = mtree.getProof(4);
    bool valid_odd = MerkleTree<>::verify(mtree.getData(4), proof_odd, mtree.getRootHash());
    cout << "Verificacion de hoja impar (#4): " 
         << (valid_odd ? "VALIDA (OK)" : "INVALIDA") << endl;

    cout << "\nVisualizacion con 5 transacciones (Layout Puro sin Pintar - Texto Plano):" << endl;
    mtree.draw(MerkleTreeLayout{}, ConsoleGraphRenderer(cout));
    cout << endl;

    cout << "Visualizacion con 5 transacciones (Pintado por el Cliente con Roles Semanticos):" << endl;
    mtree.draw(MerkleTreeLayout{merkle_painter}, ConsoleGraphRenderer(cout));
    cout << endl;

    cout << "Visualizacion con Paleta Alternativa inyectada por el Cliente:" << endl;
    mtree.draw(
        MerkleTreeLayout{[](const std::string& text, MerkleRole role) {
            switch (role) {
                case MerkleRole::Root:      return styled(text.substr(0, 8)).bold().bright_magenta().str();
                case MerkleRole::Leaf:      return styled(text.substr(0, 8)).bold().bright_cyan().str();
                case MerkleRole::CloneLeaf: return styled(text.substr(0, 8)).dim().italic().str();
                case MerkleRole::Internal:  return styled(text.substr(0, 8)).dim().str();
                case MerkleRole::Data:      return styled("<" + text + ">").bright_yellow().bold().str();
                case MerkleRole::CloneData: return styled("<" + text + " [DUP]>").dim().italic().str();
            }
            return text;
        }},
        ConsoleGraphRenderer(cout)
    );
    cout << endl;

    // Prueba de persistencia (escritura en archivo y lectura con reconstrucción exacta)
    filesystem::path merkle_path = OUTPUT_DIR_PATH / "merkle_test.txt";
    ofstream mof(merkle_path, ios::trunc);
    mof << mtree << endl;
    mof.close();

    MerkleTree<> mtree_restored;
    ifstream min(merkle_path);
    min >> mtree_restored;
    min.close();

    PrintColored(cout, "MerkleTree leido desde archivo (Persistencia):", Color::Green);
    cout << mtree_restored << endl;
    cout << "- Merkle Root original:   " << mtree.getRootHash() << endl;
    cout << "- Merkle Root restaurada: " << mtree_restored.getRootHash()
         << (mtree.getRootHash() == mtree_restored.getRootHash() ? " (IDENTICAS)" : " (DIFERENTES)")
         << endl;
}

void DemoGotoxy() {
    cout << "========================================\n";
    PrintColored(cout, "Demo Gotoxy (Coordenadas directas sin Canvas2D)", Color::Yellow);
    cout << "========================================\n\n";

    const TX box_x = 3;
    const TX box_y = 1;
    const TX box_w = 22;
    const TX box_h = 7;
    const TX word_x = 6;
    const TX word_y = 3;
    const std::string word = "hola";

    const TX total_h = box_y + box_h + 1;
    gotoxy_origin(cout, total_h);

    // Regla de coordenadas X (arriba) e Y (izquierda) para verificar visualmente
    for (TX x = box_x; x < box_x + box_w; ++x) {
        gotoxy(x, 0);
        cout << styled(x % 10).dim();
    }
    for (TX y = box_y; y < box_y + box_h; ++y) {
        gotoxy(0, y);
        cout << styled(y).dim();
    }

    // Dibujar bordes de la caja directamente con gotoxy
    gotoxy(box_x, box_y);
    cout << "┌";
    for (TX x = box_x + 1; x < box_x + box_w - 1; ++x) cout << "─";
    cout << "┐";

    for (TX y = box_y + 1; y < box_y + box_h - 1; ++y) {
        gotoxy(box_x, y);
        cout << "│";
        gotoxy(box_x + box_w - 1, y);
        cout << "│";
    }

    gotoxy(box_x, box_y + box_h - 1);
    cout << "└";
    for (TX x = box_x + 1; x < box_x + box_w - 1; ++x) cout << "─";
    cout << "┘";

    // Imprimir "hola" en una coordenada explícita (no centrada) dentro de la caja
    gotoxy(word_x, word_y);
    cout << styled(word).bright_green().bold();

    // Posicionar cursor debajo de la caja e informar la coordenada exacta
    gotoxy(0, total_h);
    cout << "Palabra '" << word << "' impresa con gotoxy(" << word_x << ", " << word_y << ")"
         << " dentro de la caja [" << box_x << ".." << (box_x + box_w - 1)
         << ", " << box_y << ".." << (box_y + box_h - 1) << "].\n\n";
}

int suma(int a, int b)           {    return a+b;    }
int resta(int a, int b)          {    return a-b;    }
int multiplicacion(int a, int b) {    return a*b;    }
int division(int a, int b)       {    return a/b;    }

void DemoPointersToFunctions(){
    cout << "\n";
    PrintColored(cout, "Pruebas para Punteros a Funciones", Color::Yellow);
    int (*pFunc1)(int,int) = &suma;
    int x = 5, y = 10;
    cout << "Suma(1) de " << x << " y " << y << " es: " << pFunc1(x,y) << endl;

    auto pFunc2 = &suma;
    cout << "Suma de " << x << " y " << y << " es: " << pFunc2(x,y) << endl;

    int ope;
    cout << "Ingrese operacion a realizar (0: suma, 1: resta, 2: multiplicacion, 3: division): ";
    cin >> ope;
    switch(ope){
        case 0: pFunc1 = &suma;           break;
        case 1: pFunc1 = &resta;          break;
        case 2: pFunc1 = &multiplicacion; break;
        case 3: pFunc1 = &division;       break;
        default: cout << "Operacion invalida" << endl; return;
    }
    cout << "Suma (switch) de " << x << " y " << y << " es: " << pFunc1(x,y) << endl;

    int (*vpf[4])(int,int) = {&suma, &resta, &multiplicacion, &division};
    cout << "Ingrese operacion a realizar (0: suma, 1: resta, 2: multiplicacion, 3: division): ";
    cin >> ope;
    int rpta = (*vpf[ope])(x,y);
    cout << "Suma (vpf): " << rpta << endl;

    using FuncPtr = int(*)(int,int);
    map<int, FuncPtr> m1 = {
        {0, &suma},
        {5, &resta},
        {8, &multiplicacion},
        {9, &division}
    };
    cout << "Ingrese operacion a realizar (0: suma, 5: resta, 8: multiplicacion, 9: division): ";
    cin >> ope;
    rpta = m1[ope](x,y);
    cout << "Suma (map): " << rpta << endl;

    enum OPE_TYPE {
        SUMA = 0,
        RESTA = 1,
        MULTIPLICACION = 2,
        DIVISION = 3
    };
    map<OPE_TYPE, FuncPtr> m2 = {
        {OPE_TYPE::SUMA, &suma},
        {OPE_TYPE::RESTA, &resta},
        {OPE_TYPE::MULTIPLICACION, &multiplicacion},
        {OPE_TYPE::DIVISION, &division}
    };
    cout << "Ingrese operacion a realizar (" << OPE_TYPE::SUMA << ": suma, " << OPE_TYPE::RESTA << ": resta, " << OPE_TYPE::MULTIPLICACION << ": multiplicacion, " << OPE_TYPE::DIVISION << ": division): ";
    cin >> ope;
    rpta = m2[static_cast<OPE_TYPE>(ope)](x,y);
    cout << "Suma (map con enum): " << rpta << endl;
}

// Datos tomados de containers/MainArbolB.cpp (versión original del profesor)
static const char* BT_KEYS_INSERT = "D1XJ2xTg8zKL9AhijOPQcEowRSp0NbW567BUfCqrs4FdtYZakHIuvGV3eMylmn";
static const char* BT_KEYS_REMOVE = "DYZakHIUwxVJ203ejOP9Qc8AdtuEop1XvTRghSNbW567BfiCqrs4FGMyzKLlmn";

template <typename BTreeT>
void TestBTree(BTreeT& bt, const string& filename) {
    // 1. Inserción: cada clave con ref = i*i (como en MainArbolB.cpp)
    for (int i = 0; BT_KEYS_INSERT[i]; ++i)
        bt.push_back(BT_KEYS_INSERT[i], Ref(i) * i);
    bt.push_back('D', 999);   // repetida: se ignora (claves únicas)
    cout << "Orden " << bt.order() << " | claves: " << bt.size()
         << " | altura: " << bt.height() << "\n";
    bt.print_tree(cout);

    // 2. Recorrido en orden (Printable / Callable)
    cout << "\nEn orden (operator<<): " << bt << "\n";
    cout << "En orden (call(PrintNode)): ";
    bt.call(PrintNode<typename BTreeT::Node>, cout);
    cout << "\n";

    // 3. Búsqueda
    for (char c : string("Aa0z!")) {
        auto node = bt.find(c);
        cout << "find('" << c << "'): ";
        if (node) cout << "encontrado, ref = " << node->getRef() << "\n";
        else      cout << "no existe\n";
    }

    // 4. Escritura en archivo y lectura (Readable)
    init_directories();
    std::filesystem::path file_path = OUTPUT_DIR_PATH / filename;
    { ofstream of(file_path); of << bt; }
    BTreeT copia(bt.order());
    { ifstream in(file_path); in >> copia; }
    cout << "Leído desde " << file_path << ": " << copia.size() << " claves\n";

    // 5. Eliminación: se muestran los primeros pasos y luego el resto en silencio
    cout << "\n";
    PrintColored(cout, "Eliminando claves:", Color::Green);
    for (int i = 0; BT_KEYS_REMOVE[i]; ++i) {
        bt.remove(BT_KEYS_REMOVE[i]);
        if (i < 3) {
            cout << "Tras eliminar '" << BT_KEYS_REMOVE[i] << "' (altura " << bt.height() << "):\n";
            bt.print_tree(cout);
        }
    }
    cout << "Tras eliminar todas: claves = " << bt.size() << ", altura = " << bt.height() << "\n";
}

// ---------------------------------------------------------------------------
// Pruebas del BTree: cada verificación imprime [OK] o [FALLA] y se cuentan.
// ---------------------------------------------------------------------------
static int g_btOk = 0, g_btTotal = 0;

void Check(bool cond, const string& msg) {
    ++g_btTotal;
    if (cond) { ++g_btOk; cout << "  " << styled("[OK]   ").bright_green() << msg << "\n"; }
    else      {           cout << "  " << styled("[FALLA]").bright_red().bold() << " " << msg << "\n"; }
}

// Texto del contenedor (operator<<): sirve para comparar dos árboles.
template <typename Container>
string ToText(const Container& c) {
    ostringstream os;
    os << c;
    return os.str();
}

// true si el recorrido respeta el orden de Compare (sin repetidos).
template <typename Tree>
bool IsSorted(const Tree& tree) {
    typename Tree::Compare comp;
    bool first = true;
    typename Tree::value_type prev{};
    for (auto& node : tree) {
        if (!first && !comp(prev, node.getValue())) return false;
        prev = node.getValue();
        first = false;
    }
    return true;
}

/**
 * Prueba 1 - Ciclo de vida: copia, movimiento, clear, reinserción,
 * escritura/lectura de archivo y árbol vacío.
 */
template <typename Tree>
void TestBTreeLifeCycle(const vector<pair<typename Tree::value_type, Ref>>& values,
                        const typename Tree::value_type& extra, const string& filename,
                        bool canRead = true) {
    PrintColored(cout, "Prueba 1: ciclo de vida (" + filename + ")", Color::Cyan);
    Tree tree(4);
    for (auto& v : values) tree.push_back(v.first, v.second);
    Check(tree.size() == values.size(), "inserta " + to_string(values.size()) + " elementos");

    Tree copy(tree);
    Check(ToText(copy) == ToText(tree), "constructor de copia: mismo contenido");
    copy.push_back(extra, 99);
    Check(copy.size() == tree.size() + 1 && !tree.contains(extra),
          "modificar la copia no cambia el original");

    Tree moved(std::move(copy));
    Check(moved.size() == values.size() + 1 && moved.contains(extra), "constructor de movimiento: recibe todo");
    Check(copy.size() == 0 && copy.begin() == copy.end(), "constructor de movimiento: el origen queda vacío");

    init_directories();
    std::filesystem::path file_path = OUTPUT_DIR_PATH / filename;
    { ofstream of(file_path); of << tree; }
    if (canRead) {
        Tree loaded;
        { ifstream in(file_path); in >> loaded; }
        Check(ToText(loaded) == ToText(tree), "escribir y leer de archivo: mismo contenido");
    } else {
        // GeneralNode::operator>> lee el valor con `is >> m_value`: con string se traga
        // hasta el siguiente espacio, incluyendo ",ref)". Pasa igual con Vector<string>.
        cout << "  " << styled("[--]   ").bright_yellow()
             << "lectura de archivo omitida: GeneralNode::operator>> no soporta string (limitación del repo)\n";
    }

    tree.clear();
    Check(tree.size() == 0 && tree.height() == 0 && tree.begin() == tree.end(), "clear deja el árbol vacío");
    Check(ToText(tree) == "[]", "árbol vacío se imprime como []");
    tree.push_back(values[0].first, values[0].second);
    Check(tree.size() == 1 && tree.contains(values[0].first), "se puede reinsertar después de clear");
}

/**
 * Prueba 2 - Inserción y eliminación: 200 claves en orden desordenado,
 * repetidas, búsqueda, borrar la mitad y luego todo.
 */
template <typename Tree>
void TestBTreeInsertRemove(size_t order) {
    PrintColored(cout, "Prueba 2: insertar y eliminar (orden " + to_string(order) + ")", Color::Cyan);
    const TX N = 200;
    Tree tree(order);
    for (TX i = 0; i < N; ++i)
        tree.push_back((i * 37) % N, i);            // 37 y 200 son coprimos: recorre 0..199 desordenado
    Check(tree.size() == size_t(N), "inserta " + to_string(N) + " claves distintas");
    Check(IsSorted(tree), "el recorrido sale ordenado según Compare");

    tree.push_back(5, 1234);
    Check(tree.size() == size_t(N) && tree.find(5)->getRef() != 1234, "una clave repetida se ignora");

    bool allFound = true;
    for (TX v = 0; v < N; ++v) allFound = allFound && tree.contains(v);
    Check(allFound && !tree.contains(N) && !tree.contains(-1), "find encuentra todas y solo esas");

    size_t h = tree.height();
    Check(h >= 2 && h <= 8, "altura razonable para 200 claves: " + to_string(h));

    for (TX v = 0; v < N; v += 2) tree.remove(v);
    bool noEvens = true;
    for (TX v = 0; v < N; v += 2) noEvens = noEvens && !tree.contains(v);
    Check(tree.size() == size_t(N / 2) && noEvens && IsSorted(tree), "borrar los pares deja solo los impares, ordenados");
    Check(!tree.remove(N + 5), "borrar una clave inexistente devuelve false");

    for (TX v = 1; v < N; v += 2) tree.remove(v);
    Check(tree.size() == 0 && tree.height() == 0 && tree.begin() == tree.end(), "borrar todo deja el árbol vacío");
}

/**
 * Prueba 3 - Concurrencia: NThreads hilos insertan (y luego borran) a la vez
 * sobre el mismo árbol. El mutex de push_back/remove debe evitar pérdidas.
 */
void TestBTreeConcurrency() {
    PrintColored(cout, "Prueba 3: concurrencia (" + to_string(NThreads) + " hilos)", Color::Cyan);
    const TX N = 20000;
    BTree<BTreeAscTraits<TX>> tree(5);

    vector<thread> workers;
    for (TX t = 0; t < NThreads; ++t)
        workers.emplace_back([&tree, t, N]() {
            for (TX i = t; i < N; i += NThreads) tree.push_back(i, i);
        });
    for (auto& w : workers) w.join();

    TXX sum = 0;
    for (auto& node : tree) sum += node.getValue();
    Check(tree.size() == size_t(N), "inserción concurrente: " + to_string(tree.size()) + " de " + to_string(N));
    Check(sum == TXX(N) * (N - 1) / 2 && IsSorted(tree), "suma y orden correctos");

    workers.clear();
    for (TX t = 0; t < NThreads; ++t)
        workers.emplace_back([&tree, t, N]() {
            for (TX i = t; i < N; i += 2 * NThreads) tree.remove(i);
        });
    for (auto& w : workers) w.join();
    Check(tree.size() == size_t(N / 2) && IsSorted(tree), "eliminación concurrente: quedan " + to_string(tree.size()));
}

void TestBTreeAll() {
    g_btOk = g_btTotal = 0;
    cout << "\n";
    cout << styled(" █ Pruebas automáticas de BTree ").pure_black().bg_bright_yellow() << "\n\n";

    TestBTreeLifeCycle<BTree<BTreeAscTraits<TX>>>({{50, 1}, {20, 2}, {80, 3}, {10, 4}, {30, 5}, {70, 6}, {90, 7}}, 60, "btree_life_int.txt");
    TestBTreeLifeCycle<BTree<BTreeDescTraits<string>>>({{"pera", 1}, {"kiwi", 2}, {"uva", 3}, {"mango", 4}, {"fresa", 5}}, "coco", "btree_life_str.txt", false);
    TestBTreeInsertRemove<BTree<BTreeAscTraits<TX>>>(3);
    TestBTreeInsertRemove<BTree<BTreeDescTraits<TX>>>(5);
    TestBTreeConcurrency();

    cout << "\n";
    if (g_btOk == g_btTotal)
        PrintColored(cout, "Resultado: " + to_string(g_btOk) + "/" + to_string(g_btTotal) + " verificaciones OK", Color::Green);
    else
        PrintColored(cout, "Resultado: " + to_string(g_btOk) + "/" + to_string(g_btTotal) + " verificaciones OK  <-- HAY FALLAS", Color::Red);
}

void DemoBTree() {
    cout << "\n";
    cout << styled(" █ Pruebas para BTree (orden 3, ascendente) ").pure_black().bg_bright_yellow() << "\n\n";
    BTree<BTreeAscTraits<char>> asc(3);
    TestBTree(asc, "btree_asc.txt");

    cout << "\n";
    cout << styled(" █ Pruebas para BTree (orden 5, descendente) ").pure_black().bg_bright_yellow() << "\n\n";
    BTree<BTreeDescTraits<char>> desc(5);
    TestBTree(desc, "btree_desc.txt");

    TestBTreeAll();
}
