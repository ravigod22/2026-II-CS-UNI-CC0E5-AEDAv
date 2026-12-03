/**
 * @file vtk_graph.h
 * @ingroup visualization
 * @brief Dibuja cualquier `Graph` del repo con VTK: vértices en círculo, aristas, flechas y etiquetas.
 *
 * Solo lo compila el objetivo `make vtk`; el resto del repo no depende de VTK.
 */

#ifndef __VTK_GRAPH_H__
#define __VTK_GRAPH_H__
#include <sstream>
#include <string>
#include <vtkNew.h>
#include <vtkMutableDirectedGraph.h>
#include <vtkMutableUndirectedGraph.h>
#include <vtkStringArray.h>
#include <vtkDataSetAttributes.h>
#include <vtkGraphLayout.h>
#include <vtkCircularLayoutStrategy.h>
#include <vtkGraphToPolyData.h>
#include <vtkEdgeCenters.h>
#include <vtkGlyphSource2D.h>
#include <vtkSphereSource.h>
#include <vtkGlyph3D.h>
#include <vtkPolyDataMapper.h>
#include <vtkLabeledDataMapper.h>
#include <vtkTextProperty.h>
#include <vtkActor.h>
#include <vtkActor2D.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkInteractorStyleImage.h>
#include <vtkWindowToImageFilter.h>
#include <vtkPNGWriter.h>

/** @brief Convierte un valor a texto para las etiquetas. */
template <typename T>
std::string VtkLabel(const T& value) {
    std::ostringstream oss;
    oss << value;
    return oss.str();
}

/** @brief Copia vértices y aristas de `graph` a un grafo de VTK, con etiquetas. */
template <typename Graph, typename VtkGraph>
void FillVtkGraph(const Graph& graph, VtkGraph* out) {
    vtkNew<vtkStringArray> vertexLabels;
    vertexLabels->SetName("vertice");
    vtkNew<vtkStringArray> edgeLabels;
    edgeLabels->SetName("arista");

    for (size_t i = 0; i < graph.size(); ++i) {
        out->AddVertex();
        vertexLabels->InsertNextValue(VtkLabel(graph.vertex(i)));
    }
    for (size_t i = 0; i < graph.size(); ++i)
        for (const auto& edge : graph.edgesOf(i)) {
            size_t to = (size_t)edge.getRef();
            if (!graph.directed() && to < i) continue;  // no dirigido: una sola vez
            out->AddEdge(i, to);
            edgeLabels->InsertNextValue(VtkLabel(edge.getValue()));
        }
    out->GetVertexData()->AddArray(vertexLabels);
    out->GetEdgeData()->AddArray(edgeLabels);
}

/** @brief Etiquetas de un arreglo de datos (`name`) sobre los puntos de `port`. */
inline void AddVtkLabels(vtkRenderer* renderer, vtkAlgorithmOutput* port, const char* name,
                         int size, double r, double g, double b, double lift = 0) {
    vtkNew<vtkLabeledDataMapper> mapper;
    mapper->SetInputConnection(port);
    mapper->SetLabelModeToLabelFieldData();
    mapper->SetFieldDataName(name);
    vtkTextProperty* text = mapper->GetLabelTextProperty();
    text->SetFontSize(size);
    text->SetColor(r, g, b);
    text->BoldOn();
    text->ShadowOff();
    text->SetJustificationToCentered();
    text->SetVerticalJustificationToCentered();
    text->SetLineOffset(lift);  // sube la etiqueta para no tapar la esfera
    vtkNew<vtkActor2D> actor;
    actor->SetMapper(mapper);
    renderer->AddActor(actor);
}

/** @brief Arma la escena: aristas, flechas (si es dirigido), vértices y etiquetas. */
inline void BuildVtkScene(vtkRenderer* renderer, vtkGraph* g, bool directed) {
    vtkNew<vtkGraphLayout> layout;
    layout->SetInputData(g);
    vtkNew<vtkCircularLayoutStrategy> circle;
    layout->SetLayoutStrategy(circle);

    vtkNew<vtkGraphToPolyData> toPoly;
    toPoly->SetInputConnection(layout->GetOutputPort());
    toPoly->EdgeGlyphOutputOn();
    toPoly->SetEdgeGlyphPosition(0.85);

    vtkNew<vtkPolyDataMapper> edgeMapper;
    edgeMapper->SetInputConnection(toPoly->GetOutputPort(0));
    edgeMapper->ScalarVisibilityOff();
    vtkNew<vtkActor> edges;
    edges->SetMapper(edgeMapper);
    edges->GetProperty()->SetColor(0.45, 0.45, 0.45);
    edges->GetProperty()->SetLineWidth(3);
    renderer->AddActor(edges);

    if (directed) {
        vtkNew<vtkGlyphSource2D> arrow;
        arrow->SetGlyphTypeToEdgeArrow();
        arrow->SetScale(0.12);
        arrow->FilledOn();
        vtkNew<vtkGlyph3D> arrows;
        arrows->SetInputConnection(0, toPoly->GetOutputPort(1));
        arrows->SetInputConnection(1, arrow->GetOutputPort());
        vtkNew<vtkPolyDataMapper> arrowMapper;
        arrowMapper->SetInputConnection(arrows->GetOutputPort());
        arrowMapper->ScalarVisibilityOff();
        vtkNew<vtkActor> arrowActor;
        arrowActor->SetMapper(arrowMapper);
        arrowActor->GetProperty()->SetColor(0.45, 0.45, 0.45);
        arrowActor->GetProperty()->SetLineWidth(3);
        renderer->AddActor(arrowActor);
    }

    vtkNew<vtkSphereSource> sphere;
    sphere->SetRadius(0.05);
    sphere->SetThetaResolution(24);
    sphere->SetPhiResolution(24);
    vtkNew<vtkGlyph3D> vertices;
    vertices->SetInputConnection(0, toPoly->GetOutputPort(0));
    vertices->SetInputConnection(1, sphere->GetOutputPort());
    vertices->ScalingOff();
    vtkNew<vtkPolyDataMapper> vertexMapper;
    vertexMapper->SetInputConnection(vertices->GetOutputPort());
    vertexMapper->ScalarVisibilityOff();
    vtkNew<vtkActor> vertexActor;
    vertexActor->SetMapper(vertexMapper);
    vertexActor->GetProperty()->SetColor(0.2, 0.5, 0.9);
    renderer->AddActor(vertexActor);

    vtkNew<vtkEdgeCenters> centers;
    centers->SetInputConnection(layout->GetOutputPort());
    AddVtkLabels(renderer, toPoly->GetOutputPort(0), "vertice", 18, 0.0, 0.0, 0.0, -28);
    AddVtkLabels(renderer, centers->GetOutputPort(), "arista", 15, 0.75, 0.1, 0.1);
}

/**
 * @brief Dibuja `graph` en una ventana, o en `png` si se indica un archivo.
 * @param graph Grafo del repo (`Graph<GraphTraits<V, E>>`).
 * @param title Título de la ventana.
 * @param png Archivo de salida; vacío = abrir ventana.
 */
template <typename Graph>
void DrawGraphVtk(const Graph& graph, const std::string& title, const std::string& png = "") {
    vtkNew<vtkRenderer> renderer;
    renderer->SetBackground(1.0, 1.0, 1.0);
    if (graph.directed()) {
        vtkNew<vtkMutableDirectedGraph> g;
        FillVtkGraph(graph, g.GetPointer());
        BuildVtkScene(renderer, g, true);
    } else {
        vtkNew<vtkMutableUndirectedGraph> g;
        FillVtkGraph(graph, g.GetPointer());
        BuildVtkScene(renderer, g, false);
    }
    renderer->ResetCamera();

    vtkNew<vtkRenderWindow> window;
    window->AddRenderer(renderer);
    window->SetSize(800, 700);
    window->SetWindowName(title.c_str());

    if (!png.empty()) {
        window->SetOffScreenRendering(1);
        window->Render();
        vtkNew<vtkWindowToImageFilter> grab;
        grab->SetInput(window);
        grab->Update();
        vtkNew<vtkPNGWriter> writer;
        writer->SetFileName(png.c_str());
        writer->SetInputConnection(grab->GetOutputPort());
        writer->Write();
        return;
    }
    vtkNew<vtkRenderWindowInteractor> interactor;
    vtkNew<vtkInteractorStyleImage> style;  // 2D: arrastrar = mover, rueda = zoom
    interactor->SetInteractorStyle(style);
    interactor->SetRenderWindow(window);
    window->Render();
    interactor->Start();
}

#endif // __VTK_GRAPH_H__
