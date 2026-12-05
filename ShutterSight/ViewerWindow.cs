using Avalonia;
using Avalonia.Animation;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Threading;
using System.IO;

namespace ShutterSight;

internal sealed class ViewerWindow : Window
{
    private readonly IReadOnlyList<PhotoItem> _photos;
    private readonly Image _image = new() { Stretch = Stretch.Uniform, Opacity = 0, RenderTransformOrigin = RelativePoint.Center };
    private readonly TextBlock _title = new();
    private readonly TextBlock _path = new();
    private readonly TextBlock _counter = new();
    private readonly TextBlock _details = new();
    private readonly TextBlock _favoriteGlyph = new();
    private readonly ScaleTransform _scale = new();
    private readonly RotateTransform _rotation = new();
    private int _index;
    private double _zoom = 1;

    public ViewerWindow(IReadOnlyList<PhotoItem> photos, int startIndex)
    {
        _photos = photos;
        _index = Math.Clamp(startIndex, 0, Math.Max(0, photos.Count - 1));
        Title = "ShutterSight · Photo";
        Width = 1200;
        Height = 780;
        MinWidth = 720;
        MinHeight = 480;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        Background = ThemePalette.Parse("#111522");
        Foreground = ThemePalette.Parse("#E6E9F1");
        var transforms = new TransformGroup();
        transforms.Children.Add(_scale);
        transforms.Children.Add(_rotation);
        _image.RenderTransform = transforms;
        _image.Transitions = new Transitions
        {
            new DoubleTransition { Property = Visual.OpacityProperty, Duration = TimeSpan.FromMilliseconds(180) }
        };
        KeyDown += Viewer_KeyDown;
        PointerWheelChanged += Viewer_PointerWheelChanged;
        Content = BuildLayout();
        ShowCurrentPhoto();
    }

    public event Action<PhotoItem>? FavoriteToggled;

    private Control BuildLayout()
    {
        var root = new Grid { Background = ThemePalette.Parse("#111522") };
        root.RowDefinitions.Add(new RowDefinition(new GridLength(62)));
        root.RowDefinitions.Add(new RowDefinition(new GridLength(1, GridUnitType.Star)));
        root.RowDefinitions.Add(new RowDefinition(new GridLength(58)));

        var header = new Border { Background = ThemePalette.Parse("#181D2A"), BorderBrush = ThemePalette.Parse("#2B3040"), BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(22, 10) };
        var headerGrid = new Grid();
        headerGrid.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        headerGrid.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        var nameStack = new StackPanel { Spacing = 4, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        _title.FontSize = 14;
        _title.FontWeight = FontWeight.SemiBold;
        _title.TextTrimming = TextTrimming.CharacterEllipsis;
        nameStack.Children.Add(_title);
        _path.FontSize = 10;
        _path.Foreground = ThemePalette.Parse("#8991A3");
        _path.TextTrimming = TextTrimming.CharacterEllipsis;
        nameStack.Children.Add(_path);
        headerGrid.Children.Add(nameStack);
        var actions = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        var favorite = ViewerButton("♡", 40);
        _favoriteGlyph.Text = "♡";
        _favoriteGlyph.FontSize = 18;
        _favoriteGlyph.Foreground = ThemePalette.Parse("#F2A9C5");
        favorite.Content = _favoriteGlyph;
        favorite.Click += Favorite_Click;
        actions.Children.Add(favorite);
        var rotate = ViewerButton("↻", 40);
        rotate.Click += (_, _) => _rotation.Angle = (_rotation.Angle + 90) % 360;
        actions.Children.Add(rotate);
        var zoomOut = ViewerButton("−", 40);
        zoomOut.Click += (_, _) => SetZoom(_zoom / 1.2);
        actions.Children.Add(zoomOut);
        var zoomIn = ViewerButton("＋", 40);
        zoomIn.Click += (_, _) => SetZoom(_zoom * 1.2);
        actions.Children.Add(zoomIn);
        var close = ViewerButton("✕", 40);
        close.Click += (_, _) => Close();
        actions.Children.Add(close);
        Grid.SetColumn(actions, 1);
        headerGrid.Children.Add(actions);
        header.Child = headerGrid;
        root.Children.Add(header);

        var imageArea = new Grid { Background = ThemePalette.Parse("#111522"), ClipToBounds = true };
        imageArea.Children.Add(_image);
        var previous = ViewerButton("‹", 44);
        previous.Height = 52;
        previous.HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Left;
        previous.VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center;
        previous.Margin = new Thickness(18, 0);
        previous.Click += (_, _) => MoveTo(_index - 1);
        imageArea.Children.Add(previous);
        var next = ViewerButton("›", 44);
        next.Height = 52;
        next.HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right;
        next.VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center;
        next.Margin = new Thickness(18, 0);
        next.Click += (_, _) => MoveTo(_index + 1);
        imageArea.Children.Add(next);
        Grid.SetRow(imageArea, 1);
        root.Children.Add(imageArea);

        var footer = new Border { Background = ThemePalette.Parse("#181D2A"), BorderBrush = ThemePalette.Parse("#2B3040"), BorderThickness = new Thickness(0, 1, 0, 0), Padding = new Thickness(22, 8) };
        var footerGrid = new Grid();
        footerGrid.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        footerGrid.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        footerGrid.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        _details.Foreground = ThemePalette.Parse("#A2A9B8");
        _details.FontSize = 11;
        _details.VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center;
        footerGrid.Children.Add(_details);
        var navigation = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 12, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        var prevText = ViewerButton("Previous", 84);
        prevText.Click += (_, _) => MoveTo(_index - 1);
        navigation.Children.Add(prevText);
        _counter.Foreground = ThemePalette.Parse("#DDE1EA");
        _counter.FontSize = 11;
        _counter.MinWidth = 55;
        _counter.TextAlignment = TextAlignment.Center;
        _counter.VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center;
        navigation.Children.Add(_counter);
        var nextText = ViewerButton("Next", 72);
        nextText.Click += (_, _) => MoveTo(_index + 1);
        navigation.Children.Add(nextText);
        Grid.SetColumn(navigation, 1);
        footerGrid.Children.Add(navigation);
        var keyboardHint = new TextBlock { Text = "Scroll to zoom  ·  ← → to navigate  ·  Esc to close", Foreground = ThemePalette.Parse("#80889A"), FontSize = 10, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        Grid.SetColumn(keyboardHint, 2);
        footerGrid.Children.Add(keyboardHint);
        footer.Child = footerGrid;
        Grid.SetRow(footer, 2);
        root.Children.Add(footer);
        return root;
    }

    private static Button ViewerButton(string text, double width)
    {
        var normalBackground = ThemePalette.Parse("#242A3A");
        var button = new Button
        {
            Content = text,
            Width = width,
            Height = 36,
            Padding = new Thickness(10, 4),
            Background = normalBackground,
            Foreground = ThemePalette.Parse("#E6E9F1"),
            BorderThickness = new Thickness(0),
            CornerRadius = new CornerRadius(8),
            FontSize = 13,
            Cursor = new Cursor(StandardCursorType.Hand)
        };
        button.PointerEntered += (_, _) => button.Background = ThemePalette.SurfaceHover;
        button.PointerExited += (_, _) => button.Background = normalBackground;
        return button;
    }

    private PhotoItem Current => _photos[_index];

    private void ShowCurrentPhoto()
    {
        if (_photos.Count == 0) return;
        try
        {
            using var stream = File.OpenRead(Current.Path);
            _image.Source = new Bitmap(stream);
            _title.Text = System.IO.Path.GetFileName(Current.Path);
            _path.Text = Current.Path;
            _counter.Text = $"{_index + 1} / {_photos.Count}";
            _details.Text = Current.Details;
            _favoriteGlyph.Text = Current.IsFavorite ? "♥" : "♡";
            _zoom = 1;
            _scale.ScaleX = _scale.ScaleY = 1;
            _rotation.Angle = 0;
            _image.Opacity = 0;
            Dispatcher.UIThread.Post(() => _image.Opacity = 1, DispatcherPriority.Render);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or NotSupportedException or ArgumentException)
        {
            _title.Text = "Unable to open photo";
            _path.Text = "This image may have been moved or damaged.";
        }
    }

    private void MoveTo(int index)
    {
        if (_photos.Count == 0) return;
        _index = (index + _photos.Count) % _photos.Count;
        ShowCurrentPhoto();
    }

    private void SetZoom(double value)
    {
        _zoom = Math.Clamp(value, 0.2, 6);
        _scale.ScaleX = _scale.ScaleY = _zoom;
    }

    private void Favorite_Click(object? sender, RoutedEventArgs e)
    {
        FavoriteToggled?.Invoke(Current);
        _favoriteGlyph.Text = Current.IsFavorite ? "♥" : "♡";
    }

    private void Viewer_KeyDown(object? sender, KeyEventArgs e)
    {
        switch (e.Key)
        {
            case Key.Left: MoveTo(_index - 1); break;
            case Key.Right: MoveTo(_index + 1); break;
            case Key.Escape: Close(); break;
            case Key.Add:
            case Key.OemPlus: SetZoom(_zoom * 1.2); break;
            case Key.Subtract:
            case Key.OemMinus: SetZoom(_zoom / 1.2); break;
        }
    }

    private void Viewer_PointerWheelChanged(object? sender, PointerWheelEventArgs e)
    {
        SetZoom(_zoom * (e.Delta.Y > 0 ? 1.12 : 1 / 1.12));
        e.Handled = true;
    }
}
