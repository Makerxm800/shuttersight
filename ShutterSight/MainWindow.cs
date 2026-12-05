using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Shapes;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform.Storage;
using Avalonia.Threading;
using System.IO;

namespace ShutterSight;

public sealed class MainWindow : Window
{
    private static readonly HashSet<string> SupportedExtensions = new(StringComparer.OrdinalIgnoreCase)
        { ".jpg", ".jpeg", ".png", ".bmp", ".gif", ".tif", ".tiff" };
    private static IBrush Ink => ThemePalette.Parse("#172033");
    private static IBrush Muted => ThemePalette.Parse("#858D9D");
    private static IBrush Accent => ThemePalette.Parse("#6558E8");
    private static IBrush Page => ThemePalette.Parse("#F5F6FA");
    private static IBrush Line => ThemePalette.Parse("#E9EBF1");
    private static IBrush Sidebar => ThemePalette.Parse("#171D2D");

    private readonly List<PhotoItem> _photos = new();
    private readonly HashSet<string> _photoPaths = new(StringComparer.OrdinalIgnoreCase);
    private readonly HashSet<string> _favoritePaths = new(StringComparer.OrdinalIgnoreCase);
    private readonly UserSettings _settings = UserSettings.Load();
    private CancellationTokenSource? _scanCancellation;
    private WrapPanel _gallery = new() { Orientation = Orientation.Horizontal };
    private TextBox _searchBox = new() { Watermark = "Search photos...", MinWidth = 220, Padding = new Thickness(12, 9) };
    private ComboBox _sortBox = new() { Width = 160, SelectedIndex = 0 };
    private TextBlock _pageTitle = new();
    private TextBlock _pageSubtitle = new();
    private TextBlock _resultCount = new();
    private TextBlock _folderHint = new();
    private TextBlock _status = new();
    private TextBlock _folderLabel = new();
    private TextBlock _allCount = new();
    private TextBlock _favoriteCount = new();
    private TextBlock _emptyTitle = new();
    private TextBlock _emptyDescription = new();
    private Border _emptyState = new();
    private bool _showFavorites;

    public MainWindow(IEnumerable<string>? startupFiles = null)
    {
        ThemePalette.SetMode(_settings.Theme);
        Title = "ShutterSight";
        Width = 1380;
        Height = 860;
        MinWidth = 950;
        MinHeight = 650;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        Background = Page;
        FontFamily = new FontFamily("Inter");
        LoadFavorites();
        Content = BuildLayout();
        AttachGalleryHandlers();
        KeyDown += MainWindow_KeyDown;
        Closed += (_, _) => _scanCancellation?.Cancel();
        RefreshGallery();
        if (_settings.RememberLastFolder && !string.IsNullOrWhiteSpace(_settings.LastFolder) && Directory.Exists(_settings.LastFolder))
            LoadFolder(_settings.LastFolder);
        if (startupFiles is not null)
        {
            var items = startupFiles.ToArray();
            foreach (var item in items)
            {
                if (Directory.Exists(item)) LoadFolder(item);
                else TryAddPhoto(item);
            }
            if (items.Length > 0)
            {
                _status.Text = $"Opened {items.Length} item{(items.Length == 1 ? "" : "s")}";
                RefreshGallery();
            }
        }
    }

    private Control BuildLayout()
    {
        var root = new Grid();
        root.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        root.RowDefinitions.Add(new RowDefinition(new GridLength(1, GridUnitType.Star)));
        root.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(230)));
        root.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));

        var topBar = new Border
        {
            Background = ThemePalette.Surface,
            BorderBrush = Line,
            BorderThickness = new Thickness(0, 0, 0, 1),
            Padding = new Thickness(22, 12)
        };
        Grid.SetRow(topBar, 0);
        Grid.SetColumnSpan(topBar, 2);
        var barGrid = new Grid();
        barGrid.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        barGrid.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        barGrid.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        barGrid.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        var brand = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 10, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        var brandIcon = new Border { Width = 36, Height = 36, Background = Accent, CornerRadius = new CornerRadius(11), Child = LensMark() };
        brand.Children.Add(brandIcon);
        brand.Children.Add(new TextBlock { Text = "ShutterSight", FontSize = 17, FontWeight = FontWeight.Bold, Foreground = Ink, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center });
        brand.Children.Add(new Border { Background = ThemePalette.Parse("#F0EEFF"), CornerRadius = new CornerRadius(10), Padding = new Thickness(8, 4), Margin = new Thickness(2, 0, 0, 0), Child = new TextBlock { Text = "PHOTO LIBRARY", Foreground = Accent, FontSize = 9, FontWeight = FontWeight.Bold } });
        barGrid.Children.Add(brand);
        var updates = MakeButton("↻  Check for updates", quiet: true);
        updates.Margin = new Thickness(0, 0, 10, 0);
        updates.Click += CheckUpdates_Click;
        Grid.SetColumn(updates, 1);
        barGrid.Children.Add(updates);
        var settingsButton = MakeButton("⚙  Settings", quiet: true);
        settingsButton.Margin = new Thickness(0, 0, 10, 0);
        settingsButton.Click += Settings_Click;
        Grid.SetColumn(settingsButton, 2);
        barGrid.Children.Add(settingsButton);
        var add = MakeButton("＋  Add photos");
        add.Click += AddPhotos_Click;
        Grid.SetColumn(add, 3);
        barGrid.Children.Add(add);
        topBar.Child = barGrid;
        root.Children.Add(topBar);

        var sidebar = BuildSidebar();
        Grid.SetRow(sidebar, 1);
        Grid.SetColumn(sidebar, 0);
        root.Children.Add(sidebar);

        var main = BuildMainContent();
        Grid.SetRow(main, 1);
        Grid.SetColumn(main, 1);
        root.Children.Add(main);
        return root;
    }

    private Control BuildSidebar()
    {
        var panel = new Grid { Background = Sidebar, Margin = new Thickness(0) };
        panel.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        panel.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        panel.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        panel.RowDefinitions.Add(new RowDefinition(new GridLength(1, GridUnitType.Star)));
        panel.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        var section = new TextBlock { Text = "YOUR SPACE", Foreground = ThemePalette.Parse("#727D95"), FontSize = 10, FontWeight = FontWeight.Bold, Margin = new Thickness(25, 27, 0, 19) };
        Grid.SetRow(section, 0);
        panel.Children.Add(section);
        var all = SidebarButton("▦", "All photos", _allCount, "#BEB7FF");
        all.Click += (_, _) => { _showFavorites = false; UpdateHeading(); RefreshGallery(); };
        Grid.SetRow(all, 1);
        panel.Children.Add(all);
        var favorites = SidebarButton("♡", "Favorites", _favoriteCount, "#E5A5C3");
        favorites.Click += (_, _) => { _showFavorites = true; UpdateHeading(); RefreshGallery(); };
        Grid.SetRow(favorites, 2);
        panel.Children.Add(favorites);

        var device = new StackPanel { Margin = new Thickness(25, 0, 20, 24), Spacing = 7 };
        device.Children.Add(new Border { Height = 1, Background = ThemePalette.Parse("#2B3347"), Margin = new Thickness(0, 0, 0, 10) });
        device.Children.Add(new TextBlock { Text = "●  ON THIS DEVICE", Foreground = ThemePalette.Parse("#727D95"), FontSize = 10, FontWeight = FontWeight.Bold });
        _folderLabel.Text = "No folder selected";
        _folderLabel.Foreground = ThemePalette.Parse("#D7DCE7");
        _folderLabel.FontSize = 12;
        _folderLabel.TextTrimming = TextTrimming.CharacterEllipsis;
        device.Children.Add(_folderLabel);
        device.Children.Add(new TextBlock { Text = "Your photos stay private.", Foreground = ThemePalette.Parse("#778198"), FontSize = 11 });
        Grid.SetRow(device, 4);
        panel.Children.Add(device);
        return panel;
    }

    private Button SidebarButton(string glyph, string label, TextBlock count, string glyphColor)
    {
        var content = new Grid { Margin = new Thickness(12, 0) };
        content.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(34)));
        content.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        content.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        content.Children.Add(new TextBlock { Text = glyph, Foreground = ThemePalette.Parse(glyphColor), FontSize = 18, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center });
        var text = new TextBlock { Text = label, Foreground = Brushes.White, FontSize = 14, FontWeight = FontWeight.SemiBold, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        Grid.SetColumn(text, 1);
        content.Children.Add(text);
        count.Foreground = ThemePalette.Parse("#AEB8CE");
        count.FontSize = 11;
        count.Margin = new Thickness(9, 1, 0, 0);
        count.VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center;
        Grid.SetColumn(count, 2);
        content.Children.Add(count);
        return new Button
        {
            Content = content,
            Height = 46,
            Margin = new Thickness(14, 2),
            Padding = new Thickness(0),
            HorizontalContentAlignment = Avalonia.Layout.HorizontalAlignment.Stretch,
            Background = ThemePalette.Parse("#302B51"),
            BorderThickness = new Thickness(0),
            CornerRadius = new CornerRadius(10),
            Cursor = new Cursor(StandardCursorType.Hand)
        };
    }

    private Control BuildMainContent()
    {
        var container = new Grid { Margin = new Thickness(34, 25, 34, 20) };
        container.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        container.RowDefinitions.Add(new RowDefinition(GridLength.Auto));
        container.RowDefinitions.Add(new RowDefinition(new GridLength(1, GridUnitType.Star)));
        container.RowDefinitions.Add(new RowDefinition(GridLength.Auto));

        var header = new Grid { Margin = new Thickness(0, 0, 0, 22) };
        header.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        header.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        var titles = new StackPanel { Spacing = 5 };
        _pageTitle.Text = "Your library";
        _pageTitle.FontSize = 29;
        _pageTitle.FontWeight = FontWeight.Bold;
        _pageTitle.Foreground = Ink;
        titles.Children.Add(_pageTitle);
        _pageSubtitle.Text = "A little space for all the moments you keep.";
        _pageSubtitle.FontSize = 13;
        _pageSubtitle.Foreground = Muted;
        titles.Children.Add(_pageSubtitle);
        header.Children.Add(titles);
        _searchBox.Width = 255;
        _searchBox.Height = 42;
        _searchBox.VerticalContentAlignment = Avalonia.Layout.VerticalAlignment.Center;
        _searchBox.Background = ThemePalette.Surface;
        _searchBox.BorderBrush = Line;
        _searchBox.BorderThickness = new Thickness(1);
        _searchBox.CornerRadius = new CornerRadius(10);
        _searchBox.FontSize = 12;
        _searchBox.Foreground = Ink;
        _searchBox.VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center;
        Grid.SetColumn(_searchBox, 1);
        header.Children.Add(_searchBox);
        Grid.SetRow(header, 0);
        container.Children.Add(header);

        var filter = new Grid { Margin = new Thickness(0, 0, 0, 15) };
        filter.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        filter.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        var filterLabels = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center, Spacing = 7 };
        _resultCount.FontSize = 12;
        _resultCount.FontWeight = FontWeight.SemiBold;
        _resultCount.Foreground = ThemePalette.Parse("#596274");
        filterLabels.Children.Add(_resultCount);
        _folderHint.FontSize = 12;
        _folderHint.Foreground = ThemePalette.Parse("#9AA1AE");
        filterLabels.Children.Add(_folderHint);
        filter.Children.Add(filterLabels);
        _sortBox.ItemsSource = new[] { "Recently modified", "Name A–Z", "Oldest first" };
        _sortBox.SelectedIndex = 0;
        _sortBox.Height = 36;
        _sortBox.Padding = new Thickness(9, 4);
        _sortBox.Background = ThemePalette.Surface;
        _sortBox.Foreground = Ink;
        _sortBox.BorderBrush = Line;
        _sortBox.CornerRadius = new CornerRadius(8);
        _sortBox.FontSize = 12;
        Grid.SetColumn(_sortBox, 1);
        filter.Children.Add(_sortBox);
        Grid.SetRow(filter, 1);
        container.Children.Add(filter);

        var galleryScroll = new ScrollViewer { VerticalScrollBarVisibility = Avalonia.Controls.Primitives.ScrollBarVisibility.Auto, HorizontalScrollBarVisibility = Avalonia.Controls.Primitives.ScrollBarVisibility.Disabled };
        galleryScroll.Content = _gallery;
        var galleryLayer = new Grid();
        galleryLayer.Children.Add(galleryScroll);
        _emptyTitle.Text = "A gallery that starts with you";
        _emptyTitle.FontSize = 20;
        _emptyTitle.FontWeight = FontWeight.SemiBold;
        _emptyTitle.Foreground = Ink;
        _emptyTitle.HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center;
        _emptyDescription.Text = "Choose a folder to bring your photos together. Everything stays on this device, exactly where it belongs.";
        _emptyDescription.TextWrapping = TextWrapping.Wrap;
        _emptyDescription.TextAlignment = TextAlignment.Center;
        _emptyDescription.FontSize = 13;
        _emptyDescription.Foreground = Muted;
        _emptyDescription.MaxWidth = 390;
        var choose = MakeButton("＋  Choose a photo folder");
        choose.HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center;
        choose.Margin = new Thickness(0, 12, 0, 0);
        choose.Click += OpenFolder_Click;
        var emptyContent = new StackPanel { HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center, Spacing = 8 };
        emptyContent.Children.Add(new Border { Width = 82, Height = 82, CornerRadius = new CornerRadius(25), Background = ThemePalette.Parse("#ECEAFF"), Child = LensMark(ThemePalette.Parse("#6558E8")), Margin = new Thickness(0, 0, 0, 8) });
        emptyContent.Children.Add(_emptyTitle);
        emptyContent.Children.Add(_emptyDescription);
        emptyContent.Children.Add(choose);
        emptyContent.Children.Add(new TextBlock { Text = "Your library stays on this device.", FontSize = 11, Foreground = ThemePalette.Parse("#9AA1AE"), HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center, Margin = new Thickness(0, 7, 0, 0) });
        _emptyState.Child = emptyContent;
        _emptyState.Background = Page;
        _emptyState.IsVisible = true;
        galleryLayer.Children.Add(_emptyState);
        Grid.SetRow(galleryLayer, 2);
        container.Children.Add(galleryLayer);

        var footer = new Grid { Margin = new Thickness(0, 12, 0, 0) };
        _status.Text = "Ready when you are";
        _status.FontSize = 11;
        _status.Foreground = ThemePalette.Parse("#9AA1AE");
        footer.Children.Add(_status);
        var privacy = new TextBlock { Text = "PRIVATE BY DESIGN  ·  NO TRACKING", Foreground = ThemePalette.Parse("#A8ADBA"), FontSize = 9, FontWeight = FontWeight.Bold, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        footer.Children.Add(privacy);
        Grid.SetRow(footer, 3);
        container.Children.Add(footer);
        return container;
    }

    private static Control LensMark(IBrush? mark = null)
    {
        mark ??= Brushes.White;
        var lens = new Grid { HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        lens.Children.Add(new Ellipse { Width = 20, Height = 20, Stroke = mark, StrokeThickness = 2.2, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center });
        lens.Children.Add(new Ellipse { Width = 7, Height = 7, Fill = mark, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Center, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center });
        return lens;
    }

    private static Button MakeButton(string label, bool quiet = false)
    {
        var normalBackground = quiet ? ThemePalette.Surface : Accent;
        var button = new Button
        {
            Content = label,
            Padding = new Thickness(15, 10),
            Background = normalBackground,
            Foreground = quiet ? Ink : Brushes.White,
            BorderBrush = quiet ? Line : Accent,
            BorderThickness = new Thickness(quiet ? 1 : 0),
            CornerRadius = new CornerRadius(9),
            FontSize = 12,
            FontWeight = FontWeight.SemiBold,
            Cursor = new Cursor(StandardCursorType.Hand)
        };
        button.PointerEntered += (_, _) => button.Background = quiet ? ThemePalette.SurfaceHover : ThemePalette.AccentHover;
        button.PointerExited += (_, _) => button.Background = normalBackground;
        return button;
    }

    private async void OpenFolder_Click(object? sender, RoutedEventArgs e)
    {
        var folders = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions
        {
            Title = "Choose a folder containing your photos",
            AllowMultiple = false
        });
        if (folders.Count > 0) LoadFolder(folders[0].Path.LocalPath);
    }

    private void Settings_Click(object? sender, RoutedEventArgs e)
    {
        var settingsWindow = new SettingsWindow(_settings, SaveSettings, TogglePcScan, _scanCancellation is not null);
        settingsWindow.Show(this);
    }

    private void TogglePcScan()
    {
        if (_scanCancellation is not null)
        {
            _scanCancellation.Cancel();
            _status.Text = "Cancelling photo scan…";
            return;
        }
        _ = ScanThisPcAsync();
    }

    private async Task ScanThisPcAsync()
    {
        using var cancellation = new CancellationTokenSource();
        _scanCancellation = cancellation;
        _folderLabel.Text = "This PC";
        _showFavorites = false;
        UpdateHeading();
        _status.Text = "Scanning connected local drives for photos…";
        try
        {
            var progress = new Progress<string>(text => Dispatcher.UIThread.Post(() => _status.Text = text));
            var paths = await Task.Run(() => PhotoScanner.FindPhotos(cancellation.Token, progress), cancellation.Token);
            var added = 0;
            foreach (var path in paths)
            {
                cancellation.Token.ThrowIfCancellationRequested();
                var count = _photos.Count;
                TryAddPhoto(path);
                if (_photos.Count != count) added++;
                if (added > 0 && added % 50 == 0)
                {
                    _status.Text = $"Loading previews… {added:N0} new photos found";
                    RefreshGallery();
                    await Task.Yield();
                }
            }
            RefreshGallery();
            _status.Text = paths.Count >= 2000
                ? $"Added {added:N0} photos. Scan limit reached (2,000 files); choose a folder for a larger library."
                : $"PC scan complete · {added:N0} new photos found";
        }
        catch (OperationCanceledException)
        {
            RefreshGallery();
            _status.Text = "Photo scan cancelled.";
        }
        catch (Exception ex)
        {
            _status.Text = $"The photo scan stopped: {ex.Message}";
        }
        finally
        {
            _scanCancellation = null;
        }
    }

    private void SaveSettings()
    {
        if (!_settings.RememberLastFolder) _settings.LastFolder = null;
        var wasDark = ThemePalette.IsDark;
        ThemePalette.SetMode(_settings.Theme);
        try { _settings.Save(); }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            _status.Text = "Settings could not be saved to your user profile.";
        }

        if (wasDark != ThemePalette.IsDark) RebuildForTheme();
    }

    private void AttachGalleryHandlers()
    {
        _searchBox.TextChanged += (_, _) => RefreshGallery();
        _sortBox.SelectionChanged += (_, _) => RefreshGallery();
    }

    private void RebuildForTheme()
    {
        var search = _searchBox.Text;
        var sortIndex = _sortBox.SelectedIndex;
        _gallery = new WrapPanel { Orientation = Orientation.Horizontal };
        _searchBox = new TextBox { Watermark = "Search photos...", MinWidth = 220, Padding = new Thickness(12, 9) };
        _sortBox = new ComboBox { Width = 160, SelectedIndex = 0 };
        _pageTitle = new TextBlock();
        _pageSubtitle = new TextBlock();
        _resultCount = new TextBlock();
        _folderHint = new TextBlock();
        _status = new TextBlock();
        _folderLabel = new TextBlock();
        _allCount = new TextBlock();
        _favoriteCount = new TextBlock();
        _emptyTitle = new TextBlock();
        _emptyDescription = new TextBlock();
        _emptyState = new Border();
        Background = Page;
        Content = BuildLayout();
        _searchBox.Text = search;
        _sortBox.SelectedIndex = sortIndex;
        AttachGalleryHandlers();
        UpdateHeading();
        RefreshGallery();
    }

    private async void AddPhotos_Click(object? sender, RoutedEventArgs e)
    {
        var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = "Add photos to ShutterSight",
            AllowMultiple = true,
            FileTypeFilter = new[]
            {
                new FilePickerFileType("Image files") { Patterns = new[] { "*.jpg", "*.jpeg", "*.png", "*.bmp", "*.gif", "*.tif", "*.tiff" } }
            }
        });
        foreach (var file in files) TryAddPhoto(file.Path.LocalPath);
        if (files.Count > 0)
        {
            _showFavorites = false;
            _status.Text = $"Added {files.Count} photo{(files.Count == 1 ? "" : "s")}";
            UpdateHeading();
            RefreshGallery();
        }
    }

    private void LoadFolder(string folder)
    {
        _photos.Clear();
        _photoPaths.Clear();
        var name = System.IO.Path.GetFileName(folder.TrimEnd(System.IO.Path.DirectorySeparatorChar, System.IO.Path.AltDirectorySeparatorChar));
        _folderLabel.Text = string.IsNullOrWhiteSpace(name) ? folder : name;
        _status.Text = "Looking for photos…";
        if (_settings.RememberLastFolder)
        {
            _settings.LastFolder = folder;
            SaveSettings();
        }
        try
        {
            foreach (var file in Directory.EnumerateFiles(folder, "*", new EnumerationOptions
            {
                RecurseSubdirectories = _settings.IncludeSubfolders,
                IgnoreInaccessible = true,
                AttributesToSkip = FileAttributes.ReparsePoint
            }))
            {
                if (SupportedExtensions.Contains(System.IO.Path.GetExtension(file))) TryAddPhoto(file);
            }
            _status.Text = _photos.Count == 0 ? "No supported photos found in this folder" : $"Loaded photos from {folder}";
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            _status.Text = "Some files could not be read. Try a folder you have access to.";
        }
        _showFavorites = false;
        UpdateHeading();
        RefreshGallery();
    }

    private void TryAddPhoto(string file)
    {
        try
        {
            var fullPath = System.IO.Path.GetFullPath(file);
            if (!File.Exists(fullPath) || !SupportedExtensions.Contains(System.IO.Path.GetExtension(fullPath))) return;
            if (_photoPaths.Contains(fullPath)) return;
            using var stream = File.OpenRead(fullPath);
            var preview = Bitmap.DecodeToWidth(stream, 320);
            _photos.Add(new PhotoItem(fullPath, preview, _favoritePaths.Contains(fullPath)));
            _photoPaths.Add(fullPath);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or NotSupportedException or ArgumentException)
        {
            // Skip damaged or unsupported images; other photos remain available.
        }
    }

    private void RefreshGallery()
    {
        IEnumerable<PhotoItem> query = _photos;
        if (_showFavorites) query = query.Where(photo => photo.IsFavorite);
        var term = _searchBox.Text?.Trim();
        if (!string.IsNullOrWhiteSpace(term)) query = query.Where(photo => photo.Name.Contains(term, StringComparison.CurrentCultureIgnoreCase));
        query = _sortBox.SelectedIndex switch
        {
            1 => query.OrderBy(photo => photo.Name, StringComparer.CurrentCultureIgnoreCase),
            2 => query.OrderBy(photo => photo.ModifiedAt),
            _ => query.OrderByDescending(photo => photo.ModifiedAt)
        };
        var visible = query.ToList();
        _gallery.Children.Clear();
        foreach (var photo in visible) _gallery.Children.Add(BuildPhotoCard(photo));
        _resultCount.Text = $"{visible.Count} photo{(visible.Count == 1 ? "" : "s")}";
        _allCount.Text = _photos.Count.ToString();
        _favoriteCount.Text = _photos.Count(photo => photo.IsFavorite).ToString();
        _emptyState.IsVisible = visible.Count == 0;
        _gallery.IsVisible = visible.Count > 0;
        var filtered = _photos.Count > 0 && visible.Count == 0;
        if (filtered)
        {
            _emptyTitle.Text = _showFavorites ? "No favorites just yet" : "No photos match your search";
            _emptyDescription.Text = _showFavorites ? "Mark any photo with the heart to keep it close. Your favorites are saved on this device." : "Try another search and we’ll look through your photo names.";
            _folderHint.Text = "Try another search, or mark a photo as a favorite.";
        }
        else if (_showFavorites)
        {
            _emptyTitle.Text = "No favorites just yet";
            _emptyDescription.Text = "Mark any photo with the heart to keep it close. Your favorites are saved on this device.";
            _folderHint.Text = _photos.Count == 0 ? "Choose a folder to get started" : "";
        }
        else
        {
            _emptyTitle.Text = "A gallery that starts with you";
            _emptyDescription.Text = "Choose a folder to bring your photos together. Everything stays on this device, exactly where it belongs.";
            _folderHint.Text = _photos.Count == 0 ? "Choose a folder or add individual images" : "";
        }
    }

    private Control BuildPhotoCard(PhotoItem photo)
    {
        var card = new Border
        {
            Width = 218,
            Height = 235,
            Margin = new Thickness(8),
            Background = ThemePalette.Surface,
            BorderBrush = ThemePalette.Parse("#ECEEF3"),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(14),
            Cursor = new Cursor(StandardCursorType.Hand)
        };
        var layout = new Grid();
        layout.RowDefinitions.Add(new RowDefinition(new GridLength(164)));
        layout.RowDefinitions.Add(new RowDefinition(new GridLength(1, GridUnitType.Star)));
        var imageBorder = new Border { Background = ThemePalette.Parse("#ECEEF3"), CornerRadius = new CornerRadius(13, 13, 0, 0), ClipToBounds = true };
        imageBorder.Child = new Image { Source = photo.Preview, Stretch = Stretch.UniformToFill };
        layout.Children.Add(imageBorder);
        var details = new Grid { Margin = new Thickness(12, 7, 9, 6) };
        details.ColumnDefinitions.Add(new ColumnDefinition(new GridLength(1, GridUnitType.Star)));
        details.ColumnDefinitions.Add(new ColumnDefinition(GridLength.Auto));
        var labels = new StackPanel { Spacing = 4, VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center };
        labels.Children.Add(new TextBlock { Text = photo.Name, FontSize = 12, FontWeight = FontWeight.SemiBold, Foreground = Ink, TextTrimming = TextTrimming.CharacterEllipsis });
        labels.Children.Add(new TextBlock { Text = photo.Details, FontSize = 10, Foreground = Muted, TextTrimming = TextTrimming.CharacterEllipsis });
        details.Children.Add(labels);
        var heart = new Button
        {
            Content = photo.IsFavorite ? "♥" : "♡",
            Foreground = ThemePalette.Parse("#6558E8"),
            Background = ThemePalette.Parse("#F5F3FF"),
            BorderThickness = new Thickness(0),
            CornerRadius = new CornerRadius(16),
            Width = 30,
            Height = 30,
            FontSize = 16,
            Cursor = new Cursor(StandardCursorType.Hand),
            VerticalAlignment = Avalonia.Layout.VerticalAlignment.Center
        };
        heart.PointerPressed += (_, e) => e.Handled = true;
        heart.Click += (_, _) => ToggleFavorite(photo);
        Grid.SetColumn(heart, 1);
        details.Children.Add(heart);
        Grid.SetRow(details, 1);
        layout.Children.Add(details);
        card.Child = layout;
        card.PointerPressed += (_, e) =>
        {
            if (e.GetCurrentPoint(card).Properties.IsLeftButtonPressed) OpenViewer(photo);
        };
        return card;
    }

    private void OpenViewer(PhotoItem photo)
    {
        var ordered = GetVisiblePhotos();
        var index = ordered.IndexOf(photo);
        if (index < 0) return;
        var viewer = new ViewerWindow(ordered, index);
        viewer.FavoriteToggled += ToggleFavorite;
        viewer.Show(this);
    }

    private List<PhotoItem> GetVisiblePhotos()
    {
        IEnumerable<PhotoItem> query = _photos;
        if (_showFavorites) query = query.Where(photo => photo.IsFavorite);
        var term = _searchBox.Text?.Trim();
        if (!string.IsNullOrWhiteSpace(term)) query = query.Where(photo => photo.Name.Contains(term, StringComparison.CurrentCultureIgnoreCase));
        return _sortBox.SelectedIndex switch
        {
            1 => query.OrderBy(photo => photo.Name, StringComparer.CurrentCultureIgnoreCase).ToList(),
            2 => query.OrderBy(photo => photo.ModifiedAt).ToList(),
            _ => query.OrderByDescending(photo => photo.ModifiedAt).ToList()
        };
    }

    private void ToggleFavorite(PhotoItem photo)
    {
        photo.IsFavorite = !photo.IsFavorite;
        if (photo.IsFavorite) _favoritePaths.Add(photo.Path);
        else _favoritePaths.Remove(photo.Path);
        SaveFavorites();
        RefreshGallery();
    }

    private void UpdateHeading()
    {
        _pageTitle.Text = _showFavorites ? "Your favorites" : "Your library";
        _pageSubtitle.Text = _showFavorites ? "The moments you want to find again." : "A little space for all the moments you keep.";
    }

    private async void CheckUpdates_Click(object? sender, RoutedEventArgs e)
    {
        _status.Text = "Checking for updates…";
        try
        {
            var result = await UpdateService.CheckLatestAsync();
            if (result is null)
            {
                _status.Text = "Automatic update check is unavailable for this private repository.";
                var openReleases = await ConfirmAsync(
                    "ShutterSight's GitHub repository is private, so this app can't query its release API without credentials. You can use a browser already signed in to GitHub to check for updates. Open the releases page?",
                    "Automatic update check unavailable");
                if (openReleases)
                {
                    try { WindowsIntegration.OpenReleasePage(); }
                    catch (Exception ex) { await MessageBoxAsync(ex.Message, "Could not open the release page"); }
                }
                return;
            }
            if (!result.IsUpdateAvailable)
            {
                _status.Text = $"You're up to date · Version {result.Version}";
                await MessageBoxAsync($"You're using the latest version of ShutterSight ({result.Version}).", "You're up to date");
                return;
            }
            var answer = await ConfirmAsync($"ShutterSight {result.Version} is available.\n\n{result.Notes}\n\nDownload and install the update now? The app will restart when ready.", "A new version is ready");
            if (!answer) return;
            if (string.IsNullOrWhiteSpace(result.DownloadUrl))
            {
                await MessageBoxAsync("This release has no update package for this Mac/Windows architecture yet. Download the latest app from the GitHub Releases page.", "Update package unavailable");
                return;
            }
            _status.Text = $"Downloading ShutterSight {result.Version}…";
            await UpdateService.DownloadAndInstallAsync(result.DownloadUrl);
            Close();
        }
        catch (Exception ex)
        {
            _status.Text = "Update check or installation failed.";
            var openReleases = await ConfirmAsync($"The update check or installation failed: {ex.Message}\n\nOpen ShutterSight releases in your browser?", "Update unavailable");
            if (openReleases)
            {
                try { WindowsIntegration.OpenReleasePage(); }
                catch (Exception openError) { await MessageBoxAsync(openError.Message, "Could not open the release page"); }
            }
        }
    }

    private async Task<bool> ConfirmAsync(string message, string title)
    {
        var dialog = new Window { Title = title, Width = 480, SizeToContent = SizeToContent.Height, WindowStartupLocation = WindowStartupLocation.CenterOwner, CanResize = false, Background = ThemePalette.Surface };
        var content = new StackPanel { Spacing = 18 };
        content.Children.Add(new TextBlock { Text = message, TextWrapping = TextWrapping.Wrap, Foreground = Ink, FontSize = 13 });
        var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right, Spacing = 10 };
        var no = MakeButton("Not now", quiet: true);
        var yes = MakeButton("Install update");
        no.Click += (_, _) => dialog.Close(false);
        yes.Click += (_, _) => dialog.Close(true);
        buttons.Children.Add(no);
        buttons.Children.Add(yes);
        content.Children.Add(buttons);
        dialog.Content = new Border { Padding = new Thickness(22), Child = content };
        return await dialog.ShowDialog<bool>(this);
    }

    private async Task MessageBoxAsync(string message, string title)
    {
        var dialog = new Window { Title = title, Width = 440, SizeToContent = SizeToContent.Height, WindowStartupLocation = WindowStartupLocation.CenterOwner, CanResize = false, Background = ThemePalette.Surface };
        var content = new StackPanel { Spacing = 18 };
        content.Children.Add(new TextBlock { Text = message, TextWrapping = TextWrapping.Wrap, Foreground = Ink, FontSize = 13 });
        var okay = MakeButton("Got it");
        okay.HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right;
        okay.Click += (_, _) => dialog.Close();
        content.Children.Add(okay);
        dialog.Content = new Border { Padding = new Thickness(22), Child = content };
        await dialog.ShowDialog(this);
    }

    private async void MainWindow_KeyDown(object? sender, KeyEventArgs e)
    {
        if (e.KeyModifiers == KeyModifiers.Control && e.Key == Key.O) await OpenFolderForShortcutAsync();
        else if (e.KeyModifiers == KeyModifiers.Control && e.Key == Key.F) _searchBox.Focus();
    }

    private async Task OpenFolderForShortcutAsync()
    {
        var folders = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions { Title = "Choose a photo folder", AllowMultiple = false });
        if (folders.Count > 0) LoadFolder(folders[0].Path.LocalPath);
    }

    private string FavoritesFile => System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ShutterSight", "favorites.json");

    private void LoadFavorites()
    {
        try
        {
            if (File.Exists(FavoritesFile))
            {
                var saved = System.Text.Json.JsonSerializer.Deserialize<List<string>>(File.ReadAllText(FavoritesFile));
                if (saved is not null) _favoritePaths.UnionWith(saved);
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or System.Text.Json.JsonException)
        {
            _favoritePaths.Clear();
        }
    }

    private void SaveFavorites()
    {
        try
        {
            Directory.CreateDirectory(System.IO.Path.GetDirectoryName(FavoritesFile)!);
            File.WriteAllText(FavoritesFile, System.Text.Json.JsonSerializer.Serialize(_favoritePaths));
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            _status.Text = "Favorite saved for this session; settings could not be written.";
        }
    }
}
