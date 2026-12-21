// Minimal declarations of the JUCE 8 API used by Resona Strings, written
// from the JUCE 8 headers' signatures, for a syntax / type check of the
// plugin sources without JUCE (-fsyntax-only). Not a JUCE replacement.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#define JUCE_CALLTYPE
#define JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(x) x (const x&) = delete; x& operator= (const x&) = delete;
#define JUCE_LEAK_DETECTOR(x)
#define jassert(x) ((void) 0)
#define jassertfalse ((void) 0)

namespace juce
{
using int64 = long long;
using uint32 = unsigned int;
using uint8 = unsigned char;
template <typename T> constexpr T jlimit (T lo, T hi, T v) noexcept { return v < lo ? lo : (hi < v ? hi : v); }
template <typename T> constexpr T jmin (T a, T b) { return b < a ? b : a; }
template <typename T> constexpr T jmin (T a, T b, T c) { return jmin (jmin (a, b), c); }
template <typename T> constexpr T jmax (T a, T b) { return a < b ? b : a; }
template <typename T> constexpr T jmax (T a, T b, T c) { return jmax (jmax (a, b), c); }
template <typename T> int roundToInt (T v) noexcept { return (int) std::lround ((double) v); }
template <typename... T> void ignoreUnused (const T&...) noexcept {}
template <typename T> struct MathConstants { static constexpr T pi = (T) 3.141592653589793, twoPi = (T) 6.283185307179586, halfPi = (T) 1.5707963267948966; };

enum NotificationType { dontSendNotification = 0, sendNotification = 1, sendNotificationSync, sendNotificationAsync };

class String
{
public:
    String() = default;
    String (const char* s) : s_ (s ? s : "") {}
    String (const std::string& s) : s_ (s) {}
    String (const String&) = default;
    String& operator= (const String&) = default;
    explicit String (int v) : s_ (std::to_string (v)) {}
    explicit String (unsigned int v) : s_ (std::to_string (v)) {}
    explicit String (long v) : s_ (std::to_string (v)) {}
    explicit String (long long v) : s_ (std::to_string (v)) {}
    explicit String (float v) : s_ (std::to_string (v)) {}
    explicit String (double v) : s_ (std::to_string (v)) {}
    String (float v, int decimals, bool sci = false);
    String (double v, int decimals, bool sci = false);
    bool isEmpty() const noexcept { return s_.empty(); }
    bool isNotEmpty() const noexcept { return ! s_.empty(); }
    int length() const noexcept { return (int) s_.size(); }
    String toUpperCase() const;
    String toLowerCase() const;
    String substring (int start, int end) const;
    String substring (int start) const;
    String trim() const;
    float getFloatValue() const noexcept;
    double getDoubleValue() const noexcept;
    int getIntValue() const noexcept;
    bool contains (const String&) const noexcept;
    bool startsWith (const String&) const noexcept;
    String replace (const String&, const String&) const;
    void clear() noexcept { s_.clear(); }
    std::string toStdString() const { return s_; }
    const char* toRawUTF8() const noexcept { return s_.c_str(); }
    String& operator+= (const String& o) { s_ += o.s_; return *this; }
    String& operator+= (const char* o) { s_ += o; return *this; }
    String& operator+= (char c) { s_ += c; return *this; }
    String& operator<< (const String& o) { s_ += o.s_; return *this; }
    String& operator<< (const char* o) { s_ += o; return *this; }
    String& operator<< (int v) { s_ += std::to_string (v); return *this; }
    bool operator== (const String& o) const noexcept { return s_ == o.s_; }
    bool operator!= (const String& o) const noexcept { return s_ != o.s_; }
    bool operator== (const char* o) const noexcept { return s_ == o; }
    bool operator!= (const char* o) const noexcept { return s_ != o; }
    bool operator< (const String& o) const noexcept { return s_ < o.s_; }
private:
    std::string s_;
};
String operator+ (const String&, const String&);
String operator+ (const char*, const String&);
String operator+ (const String&, const char*);
String operator+ (const String&, char);
String operator+ (char, const String&);

class StringArray
{
public:
    StringArray() = default;
    StringArray (std::initializer_list<const char*>);
    StringArray (const String* strings, int num);
    void add (const String&);
    int size() const noexcept;
    bool isEmpty() const noexcept;
    String operator[] (int) const noexcept;
    String joinIntoString (const String& separator) const;
    static StringArray fromTokens (const String& text, const String& breakChars, const String& quoteChars);
    bool contains (const String&) const noexcept;
    int indexOf (const String&) const noexcept;
    const String* begin() const noexcept;
    const String* end() const noexcept;
};

template <typename T>
class Array
{
public:
    Array() = default;
    void add (const T& v) { v_.push_back (v); }
    int size() const noexcept { return (int) v_.size(); }
    bool isEmpty() const noexcept { return v_.empty(); }
    T operator[] (int i) const { return v_[(size_t) i]; }
    T& getReference (int i) { return v_[(size_t) i]; }
    int indexOf (const T& v) const;
    bool contains (const T& v) const;
    void sort();
    void clear() { v_.clear(); }
    auto begin() const { return v_.begin(); }
    auto end() const { return v_.end(); }
    auto begin() { return v_.begin(); }
    auto end() { return v_.end(); }
private:
    std::vector<T> v_;
};

class Identifier
{
public:
    Identifier() = default;
    Identifier (const char*);
    Identifier (const String&);
    const String& toString() const noexcept;
    operator String() const noexcept;   // JUCE: operator StringRef
    bool operator== (const Identifier&) const noexcept;
};

class var
{
public:
    var() = default;
    var (int); var (long long); var (bool); var (double); var (float); var (const char*); var (const String&);
    operator int() const noexcept; operator float() const noexcept; operator double() const noexcept; operator bool() const noexcept;
    operator String() const;
    String toString() const;
    bool isVoid() const noexcept;
};

class File;
class XmlElement
{
public:
    explicit XmlElement (const String& tag);
    bool hasTagName (const String&) const noexcept;
    void setAttribute (const Identifier&, const String&);
    void setAttribute (const Identifier&, int);
    void setAttribute (const Identifier&, double);
    String getStringAttribute (const String&, const String& def = {}) const;
    bool writeTo (const File&) const;
    String toString() const;
};

class UndoManager;
class ValueTree
{
public:
    ValueTree() = default;
    explicit ValueTree (const Identifier& type);
    bool isValid() const noexcept;
    bool hasType (const Identifier&) const noexcept;
    Identifier getType() const noexcept;
    ValueTree& setProperty (const Identifier&, const var&, UndoManager*);
    const var& getProperty (const Identifier&) const noexcept;
    var getProperty (const Identifier&, const var& defaultReturnValue) const;
    bool hasProperty (const Identifier&) const noexcept;
    ValueTree getChildWithName (const Identifier&) const;
    void appendChild (const ValueTree&, UndoManager*);
    void removeChild (const ValueTree&, UndoManager*);
    void removeAllChildren (UndoManager*);
    int getNumChildren() const noexcept;
    ValueTree getChild (int) const;
    std::unique_ptr<XmlElement> createXml() const;
    static ValueTree fromXml (const XmlElement&);
    ValueTree createCopy() const;
    struct Iterator { ValueTree operator*() const; Iterator& operator++(); bool operator!= (const Iterator&) const; };
    Iterator begin() const noexcept;
    Iterator end() const noexcept;
};

class Result
{
public:
    bool wasOk() const noexcept;
    bool failed() const noexcept;
    explicit operator bool() const noexcept;
    bool operator!() const noexcept;
};

class File
{
public:
    File() = default;
    explicit File (const String& absolutePath);
    enum SpecialLocationType { userHomeDirectory, userDocumentsDirectory, userApplicationDataDirectory, commonApplicationDataDirectory, tempDirectory };
    enum TypesOfFileToFind { findDirectories = 1, findFiles = 2, findFilesAndDirectories = 3, ignoreHiddenFiles = 4 };
    static File getSpecialLocation (SpecialLocationType);
    static String createLegalFileName (const String&);
    File getChildFile (const String&) const;
    File getSiblingFile (const String&) const;
    Result createDirectory() const;
    bool existsAsFile() const;
    bool exists() const;
    Array<File> findChildFiles (int whatToLookFor, bool searchRecursively, const String& wildCardPattern = "*") const;
    String getFileName() const;
    String getFileNameWithoutExtension() const;
    String getFullPathName() const noexcept;
    bool moveToTrash() const;
    bool deleteFile() const;
    bool startAsProcess (const String& parameters = {}) const;
    bool operator== (const File&) const;
    bool operator!= (const File&) const;
    bool operator< (const File&) const;
};

class XmlDocument
{
public:
    static std::unique_ptr<XmlElement> parse (const File&);
    static std::unique_ptr<XmlElement> parse (const String&);
};

class MemoryBlock { public: void* getData() noexcept; size_t getSize() const noexcept; };

class Random
{
public:
    Random(); explicit Random (int64 seed);
    static Random& getSystemRandom() noexcept;
    int nextInt() noexcept; int nextInt (int maxValue) noexcept; float nextFloat() noexcept; double nextDouble() noexcept; bool nextBool() noexcept;
};

template <typename T>
struct Optional
{
    bool hasValue() const noexcept;
    explicit operator bool() const noexcept;
    const T& operator*() const;
    const T* operator->() const;
    T orFallback (T) const;
};

// --- Graphics -----------------------------------------------------------------------
template <typename T>
class Point
{
public:
    Point() = default;
    Point (T x0, T y0) : x (x0), y (y0) {}
    T getX() const noexcept { return x; }
    T getY() const noexcept { return y; }
    T getDistanceFrom (Point) const noexcept;
    Point<float> toFloat() const noexcept;
    Point<int> toInt() const noexcept;
    Point operator+ (Point o) const { return { x + o.x, y + o.y }; }
    Point operator- (Point o) const { return { x - o.x, y - o.y }; }
    T x {}, y {};
};

template <typename T>
class Rectangle
{
public:
    Rectangle() = default;
    Rectangle (T x, T y, T w, T h);
    Rectangle (T w, T h);
    T getX() const noexcept; T getY() const noexcept; T getWidth() const noexcept; T getHeight() const noexcept;
    T getRight() const noexcept; T getBottom() const noexcept; T getCentreX() const noexcept; T getCentreY() const noexcept;
    Point<T> getCentre() const noexcept; Point<T> getTopLeft() const noexcept;
    bool isEmpty() const noexcept;
    bool contains (Point<T>) const noexcept;
    template <typename O> bool contains (Point<O>) const noexcept;
    Rectangle reduced (T dx, T dy) const noexcept; Rectangle reduced (T d) const noexcept;
    Rectangle expanded (T dx, T dy) const noexcept; Rectangle expanded (T d) const noexcept;
    Rectangle removeFromTop (T); Rectangle removeFromBottom (T); Rectangle removeFromLeft (T); Rectangle removeFromRight (T);
    Rectangle withTrimmedTop (T) const noexcept; Rectangle withTrimmedBottom (T) const noexcept;
    Rectangle withTrimmedLeft (T) const noexcept; Rectangle withTrimmedRight (T) const noexcept;
    Rectangle withHeight (T) const noexcept; Rectangle withWidth (T) const noexcept;
    Rectangle withX (T) const noexcept; Rectangle withY (T) const noexcept;
    Rectangle withTop (T) const noexcept; Rectangle withLeft (T) const noexcept;
    Rectangle withBottom (T) const noexcept; Rectangle withRight (T) const noexcept;
    Rectangle withSize (T, T) const noexcept;
    Rectangle withSizeKeepingCentre (T, T) const noexcept;
    Rectangle withCentre (Point<T>) const noexcept;
    Rectangle translated (T, T) const noexcept;
    Rectangle getIntersection (Rectangle) const noexcept;
    void reduce (T, T) noexcept;
    void setBounds (T, T, T, T) noexcept;
    Rectangle<float> toFloat() const noexcept;
    Rectangle<int> toNearestInt() const noexcept;
    Rectangle<int> getSmallestIntegerContainer() const noexcept;
    bool operator== (const Rectangle&) const noexcept;
    bool operator!= (const Rectangle&) const noexcept;
};

class Colour
{
public:
    Colour() = default;
    constexpr Colour (uint32 argb) noexcept : v (argb) {}
    Colour (uint8 r, uint8 g, uint8 b);
    static Colour fromFloatRGBA (float, float, float, float);
    Colour withAlpha (float) const noexcept; Colour withMultipliedAlpha (float) const noexcept;
    Colour brighter (float amount = 0.4f) const noexcept; Colour darker (float amount = 0.4f) const noexcept;
    Colour interpolatedWith (Colour, float) const noexcept; Colour withMultipliedBrightness (float) const noexcept;
    Colour contrasting (float amount = 1.0f) const noexcept;
    float getFloatAlpha() const noexcept; uint8 getRed() const noexcept; uint8 getGreen() const noexcept; uint8 getBlue() const noexcept;
    uint32 v = 0;
};
namespace Colours { inline const Colour white { 0xffffffff }, black { 0xff000000 }, transparentBlack { 0 }; }

class ColourGradient
{
public:
    ColourGradient() = default;
    ColourGradient (Colour c1, float x1, float y1, Colour c2, float x2, float y2, bool radial);
    ColourGradient (Colour c1, Point<float>, Colour c2, Point<float>, bool radial);
    int addColour (double proportion, Colour);
};

class Justification
{
public:
    enum Flags { left = 1, right = 2, horizontallyCentred = 4, top = 8, bottom = 16, verticallyCentred = 32,
                 centred = 36, centredLeft = 33, centredRight = 34, centredTop = 12, centredBottom = 20, topLeft = 9, topRight = 10,
                 bottomLeft = 17, bottomRight = 18 };
    Justification (int flags) noexcept;
};

class FontOptions
{
public:
    FontOptions();
    FontOptions (float fontHeight);
    FontOptions (float fontHeight, int styleFlags);
    FontOptions (const String& typefaceName, float fontHeight, int styleFlags);
    FontOptions withHeight (float) const;
    FontOptions withStyle (const String&) const;
};

class Font
{
public:
    enum FontStyleFlags { plain = 0, bold = 1, italic = 2, underlined = 4 };
    Font (FontOptions);
    Font withExtraKerningFactor (float) const;
    Font withHeight (float) const;
    Font boldened() const;
    float getHeight() const noexcept;
};

class AffineTransform
{
public:
    static AffineTransform rotation (float angle) noexcept;
    static AffineTransform rotation (float angle, float pivotX, float pivotY) noexcept;
    static AffineTransform translation (float, float) noexcept;
    static AffineTransform scale (float) noexcept;
    AffineTransform translated (float, float) const noexcept;
    AffineTransform rotated (float, float, float) const noexcept;
};

class Path
{
public:
    void startNewSubPath (float, float); void startNewSubPath (Point<float>);
    void lineTo (float, float); void lineTo (Point<float>);
    void closeSubPath();
    void addCentredArc (float centreX, float centreY, float radiusX, float radiusY, float rotationOfEllipse,
                        float fromRadians, float toRadians, bool startAsNewSubPath = false);
    void addArc (float x, float y, float w, float h, float fromRadians, float toRadians, bool startAsNewSubPath = false);
    void addEllipse (Rectangle<float>);
    void addRoundedRectangle (Rectangle<float>, float);
    void addRoundedRectangle (float x, float y, float w, float h, float cornerSize);
    void addTriangle (float, float, float, float, float, float);
    void addTriangle (Point<float>, Point<float>, Point<float>);
    void addPieSegment (Rectangle<float>, float, float, float);
    void applyTransform (const AffineTransform&);
};

class PathStrokeType
{
public:
    enum JointStyle { mitered, curved, beveled };
    enum EndCapStyle { butt, square, rounded };
    PathStrokeType (float strokeThickness, JointStyle = mitered, EndCapStyle = butt) noexcept;
};

class Image
{
public:
    enum PixelFormat { UnknownFormat, RGB, ARGB, SingleChannel };
    Image() = default;
    Image (PixelFormat, int w, int h, bool clearImage);
    bool isValid() const noexcept; bool isNull() const noexcept; int getWidth() const noexcept; int getHeight() const noexcept; Rectangle<int> getBounds() const noexcept;
};

class Graphics
{
public:
    explicit Graphics (const Image&);
    void setColour (Colour);
    void setGradientFill (const ColourGradient&);
    void setFont (const Font&);
    void setOpacity (float);
    void fillAll(); void fillAll (Colour);
    void fillRect (Rectangle<int>); void fillRect (Rectangle<float>); void fillRect (int, int, int, int); void fillRect (float, float, float, float);
    void drawRect (Rectangle<int>, int lineThickness = 1); void drawRect (Rectangle<float>, float lineThickness = 1.0f);
    void fillRoundedRectangle (Rectangle<float>, float cornerSize); void fillRoundedRectangle (float, float, float, float, float);
    void drawRoundedRectangle (Rectangle<float>, float cornerSize, float lineThickness);
    void fillEllipse (Rectangle<float>); void fillEllipse (float, float, float, float);
    void drawEllipse (Rectangle<float>, float lineThickness); void drawEllipse (float, float, float, float, float);
    void drawLine (float, float, float, float); void drawLine (float, float, float, float, float);
    void drawHorizontalLine (int y, float left, float right);
    void drawVerticalLine (int x, float top, float bottom);
    void strokePath (const Path&, const PathStrokeType&, const AffineTransform& = {});
    void fillPath (const Path&); void fillPath (const Path&, const AffineTransform&);
    void drawText (const String&, Rectangle<int>, Justification, bool useEllipsesIfTooBig = true);
    void drawText (const String&, Rectangle<float>, Justification, bool useEllipsesIfTooBig = true);
    void drawText (const String&, int, int, int, int, Justification, bool useEllipsesIfTooBig = true);
    void drawFittedText (const String&, Rectangle<int>, Justification, int maximumNumberOfLines, float minimumHorizontalScale = 0.0f);
    void drawImageAt (const Image&, int, int, bool fillAlphaChannelWithCurrentBrush = false);
    void drawImage (const Image&, Rectangle<float>);
    void saveState(); void restoreState();
    void addTransform (const AffineTransform&);
    void reduceClipRegion (Rectangle<int>);
    void excludeClipRegion (Rectangle<int>);
};

// --- Components ---------------------------------------------------------------------------
class Component;
class MouseEvent
{
public:
    Point<float> position;
    Point<int> getPosition() const noexcept;
    Point<int> getMouseDownPosition() const noexcept;
    int getDistanceFromDragStartX() const noexcept; int getDistanceFromDragStartY() const noexcept;
    struct Mods { bool isPopupMenu() const noexcept; bool isRightButtonDown() const noexcept; bool isShiftDown() const noexcept; bool isCommandDown() const noexcept; } mods;
    Component* eventComponent = nullptr;
};
struct MouseWheelDetails { float deltaX, deltaY; };

class MouseListener
{
public:
    virtual ~MouseListener() = default;
    virtual void mouseDown (const MouseEvent&) {}
    virtual void mouseUp (const MouseEvent&) {}
    virtual void mouseDrag (const MouseEvent&) {}
    virtual void mouseMove (const MouseEvent&) {}
    virtual void mouseEnter (const MouseEvent&) {}
    virtual void mouseExit (const MouseEvent&) {}
    virtual void mouseDoubleClick (const MouseEvent&) {}
    virtual void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) {}
};

class LookAndFeel;
class NamedValueSet { public: bool set (const Identifier&, const var&); const var& operator[] (const Identifier&) const noexcept; var getWithDefault (const Identifier&, const var&) const; };

class Component : public MouseListener
{
public:
    Component() noexcept; explicit Component (const String& name) noexcept; ~Component() override;
    template <class Target> class SafePointer
    {
    public:
        SafePointer() = default; SafePointer (Target*); Target* getComponent() const noexcept; operator Target*() const noexcept; Target* operator->() const noexcept;
        bool operator== (std::nullptr_t) const noexcept; bool operator!= (std::nullptr_t) const noexcept;
    };
    void addAndMakeVisible (Component&, int zOrder = -1); void addAndMakeVisible (Component*, int zOrder = -1);
    void addChildComponent (Component&, int zOrder = -1); void addChildComponent (Component*, int zOrder = -1);
    void removeChildComponent (Component*);
    void setBounds (Rectangle<int>); void setBounds (int, int, int, int);
    void setSize (int, int); void setTopLeftPosition (int, int);
    Rectangle<int> getLocalBounds() const noexcept; Rectangle<int> getBounds() const noexcept;
    int getWidth() const noexcept; int getHeight() const noexcept; int getX() const noexcept; int getY() const noexcept; int getRight() const noexcept; int getBottom() const noexcept;
    void repaint(); void repaint (Rectangle<int>); void repaint (int, int, int, int);
    virtual void setVisible (bool); bool isVisible() const noexcept; bool isShowing() const;
    void setEnabled (bool); bool isEnabled() const noexcept;
    void setAlpha (float);
    void setInterceptsMouseClicks (bool, bool) noexcept;
    void addMouseListener (MouseListener*, bool wantsEventsForAllNestedChildComponents);
    void removeMouseListener (MouseListener*) noexcept;
    template <class T> T* findParentComponentOfClass() const;
    Component* getParentComponent() const noexcept;
    Component* getTopLevelComponent() const noexcept;
    void setLookAndFeel (LookAndFeel*); LookAndFeel& getLookAndFeel() const noexcept;
    void setColour (int colourID, Colour); Colour findColour (int colourID, bool inheritFromParent = false) const;
    NamedValueSet& getProperties() noexcept;
    void setName (const String&); String getName() const noexcept;
    void toFront (bool shouldGrabKeyboardFocus);
    void setWantsKeyboardFocus (bool) noexcept;
    void grabKeyboardFocus();
    int getNumChildComponents() const noexcept; Component* getChildComponent (int) const noexcept;
    virtual void paint (Graphics&) {}
    virtual void paintOverChildren (Graphics&) {}
    virtual void resized() {}
    virtual void parentHierarchyChanged() {}
    virtual void visibilityChanged() {}
    virtual void lookAndFeelChanged() {}
    virtual void enablementChanged() {}
};

class TooltipClient { public: virtual ~TooltipClient() = default; virtual String getTooltip() = 0; };
class SettableTooltipClient : public TooltipClient
{
public:
    virtual void setTooltip (const String&);
    String getTooltip() override;
};

class Timer
{
public:
    Timer() noexcept; virtual ~Timer();
    virtual void timerCallback() = 0;
    void startTimer (int ms) noexcept; void startTimerHz (int hz) noexcept; void stopTimer() noexcept; bool isTimerRunning() const noexcept;
};

class KeyPress
{
public:
    KeyPress() = default; KeyPress (int keyCode);
    static const int returnKey, escapeKey, spaceKey, deleteKey;
};

class Button : public Component, public SettableTooltipClient
{
public:
    explicit Button (const String& buttonName);
    void setButtonText (const String&); String getButtonText() const;
    void setToggleState (bool, NotificationType);
    bool getToggleState() const noexcept;
    void setClickingTogglesState (bool) noexcept;
    void setRadioGroupId (int, NotificationType = sendNotification);
    void triggerClick();
    bool isOver() const noexcept; bool isDown() const noexcept;
    std::function<void()> onClick, onStateChange;
    enum ButtonState { buttonNormal, buttonOver, buttonDown };
};

class ToggleButton : public Button { public: ToggleButton(); explicit ToggleButton (const String& buttonText); };
class TextButton : public Button
{
public:
    TextButton(); explicit TextButton (const String& buttonName); TextButton (const String& name, const String& tooltip);
    enum ColourIds { buttonColourId = 0x1000100, buttonOnColourId, textColourOffId, textColourOnId };
};

class Label : public Component, public SettableTooltipClient
{
public:
    Label (const String& componentName = {}, const String& labelText = {});
    void setText (const String&, NotificationType); String getText (bool returnActiveEditorContents = false) const;
    void setJustificationType (Justification) noexcept;
    void setFont (const Font&);
    void setEditable (bool editOnSingleClick, bool editOnDoubleClick = false, bool lossOfFocusDiscardsChanges = false);
    void setInterceptsMouseClicks (bool, bool) noexcept;
    enum ColourIds { backgroundColourId = 0x1000280, textColourId, outlineColourId, backgroundWhenEditingColourId, textWhenEditingColourId, outlineWhenEditingColourId };
};

class Slider : public Component, public SettableTooltipClient
{
public:
    enum SliderStyle { LinearHorizontal, LinearVertical, LinearBar, LinearBarVertical, Rotary, RotaryHorizontalDrag, RotaryVerticalDrag,
                       RotaryHorizontalVerticalDrag, IncDecButtons, TwoValueHorizontal, TwoValueVertical, ThreeValueHorizontal, ThreeValueVertical };
    enum TextEntryBoxPosition { NoTextBox, TextBoxLeft, TextBoxRight, TextBoxAbove, TextBoxBelow };
    enum ColourIds { backgroundColourId = 0x1001200, thumbColourId, trackColourId, rotarySliderFillColourId, rotarySliderOutlineColourId,
                     textBoxTextColourId, textBoxBackgroundColourId, textBoxHighlightColourId, textBoxOutlineColourId };
    Slider(); explicit Slider (const String& componentName);
    void setSliderStyle (SliderStyle); SliderStyle getSliderStyle() const noexcept;
    void setTextBoxStyle (TextEntryBoxPosition, bool isReadOnly, int textEntryBoxWidth, int textEntryBoxHeight);
    void setRange (double, double, double interval = 0);
    void setValue (double, NotificationType = sendNotificationAsync); double getValue() const;
    void setDoubleClickReturnValue (bool, double, int modifiers = 0) noexcept;
    void setRotaryParameters (float startAngleRadians, float endAngleRadians, bool stopAtEnd) noexcept;
    void setPopupDisplayEnabled (bool, bool, Component*, int hideTimeout = 2000);
    void setTextValueSuffix (const String&);
    void setMouseDragSensitivity (int);
    void setVelocityBasedMode (bool) noexcept;
    String getTextFromValue (double);
    std::function<void()> onValueChange, onDragStart, onDragEnd;
};

class ComboBox : public Component, public SettableTooltipClient
{
public:
    explicit ComboBox (const String& componentName = {});
    void addItem (const String&, int newItemId); void addItemList (const StringArray&, int firstItemIdOffset);
    void clear (NotificationType = sendNotificationAsync);
    void setSelectedId (int, NotificationType = sendNotificationAsync); int getSelectedId() const noexcept;
    void setSelectedItemIndex (int, NotificationType = sendNotificationAsync); int getSelectedItemIndex() const;
    int getNumItems() const noexcept; String getText() const;
    void setJustificationType (Justification) noexcept;
    std::function<void()> onChange;
    enum ColourIds { backgroundColourId = 0x1000b00, textColourId, outlineColourId, buttonColourId, arrowColourId, focusedOutlineColourId };
};

class PopupMenu
{
public:
    PopupMenu(); PopupMenu (const PopupMenu&); PopupMenu& operator= (const PopupMenu&);
    void addItem (int itemResultID, String itemText, bool isEnabled = true, bool isTicked = false);
    void addItem (String itemText, std::function<void()> action);
    void addSubMenu (String subMenuName, PopupMenu subMenu, bool isEnabled = true);
    void addSeparator();
    void addSectionHeader (String title);
    class Options
    {
    public:
        Options();
        Options withTargetComponent (Component*) const;
        Options withMinimumWidth (int) const;
        Options withMousePosition() const;
    };
    void showMenuAsync (const Options&);
    void showMenuAsync (const Options&, std::function<void (int)> callback);
    enum ColourIds { backgroundColourId = 0x1000700, textColourId, headerTextColourId, highlightedBackgroundColourId, highlightedTextColourId };
};

enum class MessageBoxIconType { NoIcon, QuestionIcon, WarningIcon, InfoIcon };
class ModalComponentManager { public: class Callback { public: virtual ~Callback() = default; virtual void modalStateFinished (int) = 0; }; };
struct ModalCallbackFunction
{
    template <typename Fn> static ModalComponentManager::Callback* create (Fn) { return nullptr; }
};

class AlertWindow : public Component
{
public:
    AlertWindow (const String& title, const String& message, MessageBoxIconType iconType, Component* associatedComponent = nullptr);
    void addTextEditor (const String& name, const String& initialContents, const String& onScreenLabel = {}, bool isPasswordBox = false);
    void addButton (const String& name, int returnValue, const KeyPress& shortcutKey1 = {}, const KeyPress& shortcutKey2 = {});
    String getTextEditorContents (const String& nameOfTextEditor) const;
    void enterModalState (bool takeKeyboardFocus = true, ModalComponentManager::Callback* callback = nullptr, bool deleteWhenDismissed = false);
    void exitModalState (int returnValue = 0);
};

class FileBrowserComponent { public: enum FileChooserFlags { openMode = 1, saveMode = 2, canSelectFiles = 4, canSelectDirectories = 8, canSelectMultipleItems = 16 }; };
class FileChooser
{
public:
    FileChooser (const String& dialogBoxTitle, const File& initialFileOrDirectory = File(), const String& filePatternsAllowed = String(), bool useOSNativeDialogBox = true);
    void launchAsync (int flags, std::function<void (const FileChooser&)>, void* previewComponent = nullptr);
    File getResult() const;
};

class TooltipWindow : public Component, private Timer
{
public:
    explicit TooltipWindow (Component* parentComponent = nullptr, int millisecondsBeforeTipAppears = 700);
    enum ColourIds { backgroundColourId = 0x1001b00, textColourId, outlineColourId };
private:
    void timerCallback() override;
};
class BubbleComponent { public: enum ColourIds { backgroundColourId = 0x1000af0, outlineColourId }; };
class ResizableWindow { public: enum ColourIds { backgroundColourId = 0x1005700 }; };

class LookAndFeel
{
public:
    virtual ~LookAndFeel();
    void setColour (int colourID, Colour) noexcept;
    Colour findColour (int colourID) const noexcept;
    static void setDefaultLookAndFeel (LookAndFeel*) noexcept;
};
class LookAndFeel_V2 : public LookAndFeel
{
public:
    virtual void drawButtonBackground (Graphics&, Button&, const Colour& backgroundColour, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown);
    virtual void drawButtonText (Graphics&, TextButton&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown);
    virtual void drawToggleButton (Graphics&, ToggleButton&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown);
    virtual void drawRotarySlider (Graphics&, int x, int y, int width, int height, float sliderPosProportional, float rotaryStartAngle, float rotaryEndAngle, Slider&);
    virtual void drawLinearSlider (Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos, float maxSliderPos, Slider::SliderStyle, Slider&);
    virtual void drawComboBox (Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY, int buttonW, int buttonH, ComboBox&);
    virtual Font getComboBoxFont (ComboBox&);
    virtual Label* createSliderTextBox (Slider&);
    virtual Font getTextButtonFont (TextButton&, int buttonHeight);
    virtual void drawLabel (Graphics&, Label&);
    virtual void drawPopupMenuBackground (Graphics&, int width, int height);
    virtual Font getPopupMenuFont();
    virtual void drawTooltip (Graphics&, const String& text, int width, int height);
};
class LookAndFeel_V3 : public LookAndFeel_V2 {};
class LookAndFeel_V4 : public LookAndFeel_V3 { public: LookAndFeel_V4(); };

// --- Audio -------------------------------------------------------------------------------
class ScopedNoDenormals { public: ScopedNoDenormals() noexcept; ~ScopedNoDenormals() noexcept; };
class ScopedJuceInitialiser_GUI { public: ScopedJuceInitialiser_GUI(); ~ScopedJuceInitialiser_GUI(); };

template <typename T>
class AudioBuffer
{
public:
    AudioBuffer() = default;
    AudioBuffer (int numChannels, int numSamples);
    int getNumChannels() const noexcept; int getNumSamples() const noexcept;
    T* getWritePointer (int channel) noexcept; T* getWritePointer (int channel, int sampleIndex) noexcept;
    const T* getReadPointer (int channel) const noexcept; const T* getReadPointer (int channel, int sampleIndex) const noexcept;
    void clear() noexcept; void clear (int startSample, int numSamples) noexcept; void clear (int channel, int startSample, int numSamples) noexcept;
    void copyFrom (int destChannel, int destStartSample, const AudioBuffer& source, int sourceChannel, int sourceStartSample, int numSamples) noexcept;
    T getSample (int channel, int sampleIndex) const noexcept;
    void setSize (int, int, bool keepExistingContent = false, bool clearExtraSpace = false, bool avoidReallocating = false);
    void applyGain (T) noexcept;
};

class MidiMessage
{
public:
    MidiMessage() noexcept;
    static MidiMessage noteOn (int channel, int noteNumber, float velocity) noexcept;
    static MidiMessage noteOn (int channel, int noteNumber, uint8 velocity) noexcept;
    static MidiMessage noteOff (int channel, int noteNumber, float velocity) noexcept;
    static MidiMessage noteOff (int channel, int noteNumber) noexcept;
    static MidiMessage controllerEvent (int channel, int controllerType, int value) noexcept;
    static String getMidiNoteName (int noteNumber, bool useSharps, bool includeOctaveNumber, int octaveNumForMiddleC);
    int getChannel() const noexcept;
    bool isNoteOn (bool returnTrueForVelocity0 = false) const noexcept; bool isNoteOff (bool returnTrueForNoteOnVelocity0 = true) const noexcept;
    int getNoteNumber() const noexcept; float getFloatVelocity() const noexcept; uint8 getVelocity() const noexcept;
    bool isController() const noexcept; int getControllerNumber() const noexcept; int getControllerValue() const noexcept;
    bool isPitchWheel() const noexcept; int getPitchWheelValue() const noexcept;
    bool isChannelPressure() const noexcept; int getChannelPressureValue() const noexcept;
    bool isAftertouch() const noexcept; int getAfterTouchValue() const noexcept;
    bool isAllNotesOff() const noexcept; bool isAllSoundOff() const noexcept; bool isResetAllControllers() const noexcept;
    bool isProgramChange() const noexcept; int getProgramChangeNumber() const noexcept;
    bool isMidiClock() const noexcept; bool isMidiStart() const noexcept; bool isMidiContinue() const noexcept; bool isMidiStop() const noexcept;
    bool isSongPositionPointer() const noexcept; int getSongPositionPointerMidiBeat() const noexcept;
    bool isSustainPedalOn() const noexcept; bool isSustainPedalOff() const noexcept;
    double getTimeStamp() const noexcept;
};
struct MidiMessageMetadata { MidiMessage getMessage() const; int samplePosition; int numBytes; const uint8* data; };
class MidiBuffer
{
public:
    void addEvent (const MidiMessage&, int sampleNumber);
    void clear() noexcept; bool isEmpty() const noexcept; int getNumEvents() const noexcept;
    struct Iterator { MidiMessageMetadata operator*() const noexcept; Iterator& operator++() noexcept; bool operator!= (const Iterator&) const noexcept; };
    Iterator begin() const noexcept; Iterator end() const noexcept;
};

class AudioChannelSet
{
public:
    static AudioChannelSet stereo(); static AudioChannelSet mono(); static AudioChannelSet disabled();
    bool isDisabled() const noexcept; int size() const noexcept;
    bool operator== (const AudioChannelSet&) const noexcept; bool operator!= (const AudioChannelSet&) const noexcept;
};

class AudioPlayHead
{
public:
    class PositionInfo
    {
    public:
        Optional<double> getBpm() const; Optional<double> getPpqPosition() const; bool getIsPlaying() const; bool getIsLooping() const;
        Optional<int64> getTimeInSamples() const; Optional<double> getPpqPositionOfLastBarStart() const;
    };
    virtual ~AudioPlayHead() = default;
    virtual Optional<PositionInfo> getPosition() const = 0;
};

class AudioProcessor;
class AudioProcessorParameter
{
public:
    virtual ~AudioProcessorParameter();
    virtual float getValue() const = 0;
    void setValueNotifyingHost (float newValue);
    void beginChangeGesture(); void endChangeGesture();
    virtual float getDefaultValue() const = 0;
    virtual String getName (int maximumStringLength) const = 0;
    virtual int getNumSteps() const;
    virtual bool isAutomatable() const;
    int getParameterIndex() const noexcept;
};
class HostedAudioProcessorParameter : public AudioProcessorParameter { public: virtual String getParameterID() const = 0; };
template <typename T>
class NormalisableRange
{
public:
    NormalisableRange() = default;
    NormalisableRange (T rangeStart, T rangeEnd, T intervalValue, T skewFactor, bool useSymmetricSkew = false) noexcept;
    NormalisableRange (T rangeStart, T rangeEnd, T intervalValue) noexcept;
    NormalisableRange (T rangeStart, T rangeEnd) noexcept;
    void setSkewForCentre (T centrePointValue) noexcept;
    T convertTo0to1 (T) const noexcept; T convertFrom0to1 (T) const noexcept; T snapToLegalValue (T) const noexcept;
    T start {}, end {}, interval {}, skew {};
};
class RangedAudioParameter : public HostedAudioProcessorParameter
{
public:
    virtual const NormalisableRange<float>& getNormalisableRange() const = 0;
    float convertTo0to1 (float v) const noexcept; float convertFrom0to1 (float v) const noexcept;
    String getParameterID() const override;
};
class ParameterID { public: ParameterID() = default; template <typename S> ParameterID (const S& identifier, int versionHint = 0); String getParamID() const; };

template <typename Derived, typename Value>
class AttributesBase
{
public:
    using StringFromValue = std::function<String (Value, int)>;
    using ValueFromString = std::function<Value (const String&)>;
    Derived withStringFromValueFunction (StringFromValue) const;
    Derived withValueFromStringFunction (ValueFromString) const;
    Derived withLabel (String) const;
    Derived withAutomatable (bool) const;
    Derived withMeta (bool) const;
};
class AudioParameterFloatAttributes : public AttributesBase<AudioParameterFloatAttributes, float> {};
class AudioParameterIntAttributes : public AttributesBase<AudioParameterIntAttributes, int> {};
class AudioParameterBoolAttributes : public AttributesBase<AudioParameterBoolAttributes, bool> {};
class AudioParameterChoiceAttributes : public AttributesBase<AudioParameterChoiceAttributes, int> {};

class AudioParameterFloat : public RangedAudioParameter
{
public:
    AudioParameterFloat (const ParameterID&, const String& name, NormalisableRange<float>, float defaultValue,
                         const AudioParameterFloatAttributes& = {});
    AudioParameterFloat (const ParameterID&, const String& name, float min, float max, float defaultValue);
    float get() const noexcept;
    float getValue() const override; float getDefaultValue() const override; String getName (int) const override;
    const NormalisableRange<float>& getNormalisableRange() const override;
};
class AudioParameterInt : public RangedAudioParameter
{
public:
    AudioParameterInt (const ParameterID&, const String& name, int minValue, int maxValue, int defaultValue, const AudioParameterIntAttributes& = {});
    int get() const noexcept;
    float getValue() const override; float getDefaultValue() const override; String getName (int) const override;
    const NormalisableRange<float>& getNormalisableRange() const override;
};
class AudioParameterBool : public RangedAudioParameter
{
public:
    AudioParameterBool (const ParameterID&, const String& name, bool defaultValue, const AudioParameterBoolAttributes& = {});
    bool get() const noexcept;
    float getValue() const override; float getDefaultValue() const override; String getName (int) const override;
    const NormalisableRange<float>& getNormalisableRange() const override;
};
class AudioParameterChoice : public RangedAudioParameter
{
public:
    AudioParameterChoice (const ParameterID&, const String& name, const StringArray& choices, int defaultItemIndex, const AudioParameterChoiceAttributes& = {});
    int getIndex() const noexcept;
    const StringArray choices;
    float getValue() const override; float getDefaultValue() const override; String getName (int) const override;
    const NormalisableRange<float>& getNormalisableRange() const override;
};

class AudioProcessorParameterGroup
{
public:
    AudioProcessorParameterGroup();
    AudioProcessorParameterGroup (String groupID, String groupName, String subgroupSeparator);
    template <typename... Args> void addChild (std::unique_ptr<Args>... children);
};

class AudioProcessorEditor;
class AudioProcessor
{
public:
    struct BusesLayout
    {
        Array<AudioChannelSet> inputBuses, outputBuses;
        AudioChannelSet getMainOutputChannelSet() const noexcept; AudioChannelSet getMainInputChannelSet() const noexcept;
    };
    struct BusesProperties
    {
        BusesProperties withInput (const String&, const AudioChannelSet&, bool activeByDefault = true) const;
        BusesProperties withOutput (const String&, const AudioChannelSet&, bool activeByDefault = true) const;
    };
    class Bus { public: bool isEnabled() const noexcept; int getNumberOfChannels() const noexcept; };
    AudioProcessor(); explicit AudioProcessor (const BusesProperties&);
    virtual ~AudioProcessor();
    virtual const String getName() const = 0;
    virtual void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) = 0;
    virtual void releaseResources() = 0;
    virtual void processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages) = 0;
    virtual bool isBusesLayoutSupported (const BusesLayout&) const;
    virtual double getTailLengthSeconds() const = 0;
    virtual bool acceptsMidi() const = 0; virtual bool producesMidi() const = 0; virtual bool isMidiEffect() const;
    virtual AudioProcessorEditor* createEditor() = 0; virtual bool hasEditor() const = 0;
    virtual int getNumPrograms() = 0; virtual int getCurrentProgram() = 0; virtual void setCurrentProgram (int) = 0;
    virtual const String getProgramName (int) = 0; virtual void changeProgramName (int, const String&) = 0;
    virtual void getStateInformation (MemoryBlock& destData) = 0;
    virtual void setStateInformation (const void* data, int sizeInBytes) = 0;
    AudioPlayHead* getPlayHead() const noexcept;
    double getSampleRate() const noexcept; int getBlockSize() const noexcept;
    void setLatencySamples (int);
    int getTotalNumInputChannels() const noexcept; int getTotalNumOutputChannels() const noexcept;
    int getBusCount (bool isInput) const noexcept; Bus* getBus (bool isInput, int busIndex) noexcept;
    AudioBuffer<float> getBusBuffer (AudioBuffer<float>& processBlockBuffer, bool isInput, int busIndex) const;
    const Array<AudioProcessorParameter*>& getParameters() const;
    void setPlayConfigDetails (int numIns, int numOuts, double sampleRate, int blockSize);
    void updateHostDisplay();
    static void copyXmlToBinary (const XmlElement&, MemoryBlock& destData);
    static std::unique_ptr<XmlElement> getXmlFromBinary (const void* data, int sizeInBytes);
};

class AudioProcessorEditor : public Component
{
public:
    explicit AudioProcessorEditor (AudioProcessor&) noexcept; explicit AudioProcessorEditor (AudioProcessor*) noexcept;
    ~AudioProcessorEditor() override;
    void setResizable (bool allowHostToResize, bool useBottomRightCornerResizer);
    void setResizeLimits (int newMinimumWidth, int newMinimumHeight, int newMaximumWidth, int newMaximumHeight) noexcept;
    struct Constrainer { void setFixedAspectRatio (double) noexcept; };
    Constrainer* getConstrainer() noexcept;
    AudioProcessor* getAudioProcessor() const noexcept;
    AudioProcessor& processor;
};

class AudioProcessorValueTreeState
{
public:
    class ParameterLayout
    {
    public:
        ParameterLayout();
        template <typename... Items> void add (std::unique_ptr<Items>... items);
        template <typename It> void add (It begin, It end);
    };
    AudioProcessorValueTreeState (AudioProcessor&, UndoManager*, const Identifier& valueTreeType, ParameterLayout);
    RangedAudioParameter* getParameter (const String& parameterID) const noexcept;
    std::atomic<float>* getRawParameterValue (const String& parameterID) const noexcept;
    ValueTree copyState();
    void replaceState (const ValueTree&);
    ValueTree state;
    class SliderAttachment { public: SliderAttachment (AudioProcessorValueTreeState&, const String&, Slider&); };
    class ComboBoxAttachment { public: ComboBoxAttachment (AudioProcessorValueTreeState&, const String&, ComboBox&); };
    class ButtonAttachment { public: ButtonAttachment (AudioProcessorValueTreeState&, const String&, Button&); };
};

class AudioFormatReader
{
public:
    virtual ~AudioFormatReader();
    bool read (AudioBuffer<float>* buffer, int startSampleInDestBuffer, int numSamples, int64 readerStartSample, bool useReaderLeftChan, bool useReaderRightChan);
    double sampleRate = 0; unsigned int bitsPerSample = 0; int64 lengthInSamples = 0; unsigned int numChannels = 0;
};
class AudioFormatManager
{
public:
    void registerBasicFormats();
    AudioFormatReader* createReaderFor (const File&);
};
class LagrangeInterpolator
{
public:
    void reset() noexcept;
    int process (double speedRatio, const float* inputSamples, float* outputSamples, int numOutputSamplesToProduce) noexcept;
};
} // namespace juce
