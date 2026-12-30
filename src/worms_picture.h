#pragma once
#include "worms_world.h"
#include <QPointer>
#include <QUrl>

// Something drawn from the world: redrawn after every step.
class WormsView : public QQuickItem {
  Q_OBJECT
  QML_ANONYMOUS
  Q_PROPERTY(WormsDirt *dirt READ dirt WRITE setDirt NOTIFY changed)
  Q_PROPERTY(QQuickItem *cells MEMBER m_cells NOTIFY changed)       // the ShaderEffectSource over `dirt`
  Q_PROPERTY(QUrl shaders MEMBER m_shaders NOTIFY changed)          // folder with the .qsb files, ending in /
public:
  WormsView();
  WormsDirt *dirt() const { return m_dirt; }
  void setDirt(WormsDirt *);
signals:
  void changed();
protected:
  QSGTextureProvider *cellTexture() const;
  QPointer<WormsDirt> m_dirt;
  QPointer<QQuickItem> m_cells;
  QUrl m_shaders;
};

// Earth, stone, tunnels and bulges, over the parts of the screen that have any.
class WormsEarth : public WormsView {
  Q_OBJECT
  QML_ELEMENT
protected:
  QSGNode *updatePaintNode(QSGNode *, UpdatePaintNodeData *) override;
};

// One draw list: in front of the dirt, or behind it, seen only through the openings.
class WormsSprites : public WormsView {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(bool front MEMBER m_front NOTIFY changed)
protected:
  QSGNode *updatePaintNode(QSGNode *, UpdatePaintNodeData *) override;
private:
  bool m_front = true;
};
