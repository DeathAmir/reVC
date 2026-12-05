using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using Gexter;
using GtaImg;

namespace GxtEditor;

internal sealed class EditorForm : Form
{
    readonly TabControl tabs = new() { Dock = DockStyle.Fill };
    readonly ToolStripStatusLabel status = new("Ready");
    readonly ListBox tables = new() { Dock = DockStyle.Fill };
    readonly DataGridView gxtGrid = Grid();
    readonly TextBox gxtText = new() { Dock = DockStyle.Fill, Multiline = true, ScrollBars = ScrollBars.Both, AcceptsReturn = true, Font = new("Consolas", 10) };
    readonly TextBox filter = new() { Width = 200, PlaceholderText = "Search key or text" };
    readonly DataGridView scmGrid = Grid();
    readonly NumericUpDown scmPage = new() { Width = 85, Minimum = 0 };
    readonly TextBox scmAscii = new() { Dock = DockStyle.Bottom, Height = 54, Multiline = true, ReadOnly = true, Font = new("Consolas", 9) };
    readonly DataGridView imgGrid = Grid();
    GxtFile gxt;
    GxtTable table;
    byte[] scm;
    string scmFile;
    IMGArchive img;
    string imgFile;
    readonly List<ImgItem> imgItems = new();
    bool loadingScm;

    public EditorForm()
    {
        Text = "GXT Editor";
        Size = new(1260, 820);
        MinimumSize = new(980, 650);
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Color.FromArgb(29, 33, 42);
        ForeColor = Color.Gainsboro;
        Font = new("Segoe UI", 9);
        KeyPreview = true;
        var menu = new MenuStrip();
        var file = new ToolStripMenuItem("File");
        file.DropDownItems.Add("Open GXT", null, (_, _) => OpenGxt());
        file.DropDownItems.Add("Open SCM", null, (_, _) => OpenScm());
        file.DropDownItems.Add("Open IMG", null, (_, _) => OpenImg());
        file.DropDownItems.Add(new ToolStripSeparator());
        file.DropDownItems.Add("Save GXT As", null, (_, _) => SaveGxt());
        file.DropDownItems.Add("Save SCM As", null, (_, _) => SaveScm());
        file.DropDownItems.Add("Rebuild IMG As", null, (_, _) => SaveImg());
        file.DropDownItems.Add(new ToolStripSeparator());
        file.DropDownItems.Add("Exit", null, (_, _) => Close());
        menu.Items.Add(file);
        var strip = new StatusStrip();
        strip.Items.Add(status);
        BuildGxt();
        BuildScm();
        BuildImg();
        Controls.Add(tabs);
        Controls.Add(strip);
        Controls.Add(menu);
        MainMenuStrip = menu;
        KeyDown += (_, e) =>
        {
            if (!e.Control) return;
            if (e.KeyCode == Keys.O) { if (tabs.SelectedIndex == 0) OpenGxt(); else if (tabs.SelectedIndex == 1) OpenScm(); else OpenImg(); e.SuppressKeyPress = true; }
            if (e.KeyCode == Keys.S) { if (tabs.SelectedIndex == 0) SaveGxt(); else if (tabs.SelectedIndex == 1) SaveScm(); else SaveImg(); e.SuppressKeyPress = true; }
        };
        FormClosing += (_, _) => img?.Dispose();
    }

    static DataGridView Grid() => new()
    {
        Dock = DockStyle.Fill, BackgroundColor = Color.FromArgb(23, 27, 35), BorderStyle = BorderStyle.None,
        GridColor = Color.FromArgb(54, 62, 75), EnableHeadersVisualStyles = false, RowHeadersVisible = false,
        AllowUserToAddRows = false, AllowUserToDeleteRows = false, MultiSelect = false,
        SelectionMode = DataGridViewSelectionMode.FullRowSelect, AutoSizeRowsMode = DataGridViewAutoSizeRowsMode.None,
        ColumnHeadersDefaultCellStyle = new() { BackColor = Color.FromArgb(43, 50, 63), ForeColor = Color.White },
        DefaultCellStyle = new() { BackColor = Color.FromArgb(27, 31, 40), ForeColor = Color.Gainsboro, SelectionBackColor = Color.FromArgb(55, 82, 116), SelectionForeColor = Color.White },
        RowTemplate = { Height = 25 }
    };

    Button Btn(string label, Action action)
    {
        var b = new Button { Text = label, AutoSize = true, Height = 30, FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(48, 58, 73), ForeColor = Color.White };
        b.Click += (_, _) => Safe(action);
        return b;
    }

    FlowLayoutPanel Bar() => new() { Dock = DockStyle.Fill, AutoSize = true, WrapContents = true };

    void BuildGxt()
    {
        var page = new TabPage("GXT Text") { BackColor = BackColor, ForeColor = ForeColor };
        var layout = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new(8), RowCount = 3, ColumnCount = 1 };
        layout.RowStyles.Add(new(SizeType.AutoSize));
        layout.RowStyles.Add(new(SizeType.Percent, 100));
        layout.RowStyles.Add(new(SizeType.Absolute, 180));
        var bar = Bar();
        bar.Controls.Add(Btn("Open", OpenGxt));
        bar.Controls.Add(Btn("Save As", SaveGxt));
        bar.Controls.Add(Btn("Add Entry", AddGxt));
        bar.Controls.Add(Btn("Delete Entry", DeleteGxt));
        bar.Controls.Add(new Label { Text = "Search", AutoSize = true, Padding = new(6, 7, 0, 0) });
        bar.Controls.Add(filter);
        layout.Controls.Add(bar, 0, 0);
        var split = new SplitContainer { Dock = DockStyle.Fill, SplitterDistance = 205 };
        split.Panel1.Controls.Add(tables);
        gxtGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Key", HeaderText = "Key", Width = 150, ReadOnly = true });
        gxtGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Text", HeaderText = "Text", AutoSizeMode = DataGridViewAutoSizeColumnMode.Fill, ReadOnly = true });
        split.Panel2.Controls.Add(gxtGrid);
        layout.Controls.Add(split, 0, 1);
        var editor = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 2 };
        editor.RowStyles.Add(new(SizeType.Percent, 100));
        editor.RowStyles.Add(new(SizeType.Absolute, 36));
        editor.Controls.Add(gxtText, 0, 0);
        var editbar = Bar();
        editbar.FlowDirection = FlowDirection.RightToLeft;
        editbar.Controls.Add(Btn("Apply Text", ApplyGxt));
        editbar.Controls.Add(new Label { Text = "Edit selected entry text", AutoSize = true, Padding = new(8, 7, 0, 0), ForeColor = Color.Silver });
        editor.Controls.Add(editbar, 0, 1);
        layout.Controls.Add(editor, 0, 2);
        page.Controls.Add(layout);
        tabs.TabPages.Add(page);
        tables.SelectedIndexChanged += (_, _) => SelectTable();
        gxtGrid.SelectionChanged += (_, _) => LoadGxtText();
        filter.TextChanged += (_, _) => RefreshGxt();
    }

    void BuildScm()
    {
        var page = new TabPage("SCM Hex") { BackColor = BackColor, ForeColor = ForeColor };
        var layout = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new(8), RowCount = 2 };
        layout.RowStyles.Add(new(SizeType.AutoSize));
        layout.RowStyles.Add(new(SizeType.Percent, 100));
        var bar = Bar();
        bar.Controls.Add(Btn("Open", OpenScm));
        bar.Controls.Add(Btn("Save As", SaveScm));
        bar.Controls.Add(new Label { Text = "Page", AutoSize = true, Padding = new(8, 7, 0, 0) });
        bar.Controls.Add(scmPage);
        bar.Controls.Add(Btn("Find Hex", FindScm));
        bar.Controls.Add(new Label { Text = "Raw byte editor — no opcode assembler", AutoSize = true, ForeColor = Color.Silver, Padding = new(8, 7, 0, 0) });
        layout.Controls.Add(bar, 0, 0);
        scmGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Offset", HeaderText = "Offset", Width = 105, ReadOnly = true });
        for (int i = 0; i < 16; i++) scmGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "B" + i, HeaderText = i.ToString("X"), Width = 43, MaxInputLength = 2 });
        scmGrid.CellValidating += (_, e) =>
        {
            if (e.ColumnIndex == 0 || string.IsNullOrWhiteSpace(Convert.ToString(e.FormattedValue))) return;
            if (!TryParseHexByte(Convert.ToString(e.FormattedValue), out byte parsed))
            { e.Cancel = true; MessageBox.Show(this, "Enter a hexadecimal byte from 00 to FF."); }
        };
        scmGrid.CellEndEdit += ScmCellChanged;
        var panel = new Panel { Dock = DockStyle.Fill };
        panel.Controls.Add(scmGrid);
        panel.Controls.Add(scmAscii);
        layout.Controls.Add(panel, 0, 1);
        page.Controls.Add(layout);
        tabs.TabPages.Add(page);
        scmPage.ValueChanged += (_, _) => RefreshScm();
    }

    void BuildImg()
    {
        var page = new TabPage("IMG Archive") { BackColor = BackColor, ForeColor = ForeColor };
        var layout = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new(8), RowCount = 2 };
        layout.RowStyles.Add(new(SizeType.AutoSize));
        layout.RowStyles.Add(new(SizeType.Percent, 100));
        var bar = Bar();
        bar.Controls.Add(Btn("Open", OpenImg));
        bar.Controls.Add(Btn("Rebuild / Save As", SaveImg));
        bar.Controls.Add(Btn("Import", ImportImg));
        bar.Controls.Add(Btn("Replace", ReplaceImg));
        bar.Controls.Add(Btn("Rename", RenameImg));
        bar.Controls.Add(Btn("Delete", DeleteImg));
        bar.Controls.Add(Btn("Extract Selected", ExtractImg));
        bar.Controls.Add(Btn("Extract All", ExtractAllImg));
        layout.Controls.Add(bar, 0, 0);
        imgGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Name", HeaderText = "Entry", Width = 260 });
        imgGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Size", HeaderText = "Bytes", Width = 130, ReadOnly = true });
        imgGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Offset", HeaderText = "Offset (blocks)", Width = 140, ReadOnly = true });
        imgGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "Blocks", HeaderText = "Blocks", Width = 100, ReadOnly = true });
        imgGrid.CellEndEdit += ImgNameChanged;
        layout.Controls.Add(imgGrid, 0, 1);
        page.Controls.Add(layout);
        tabs.TabPages.Add(page);
    }

    void OpenGxt()
    {
        using var d = new OpenFileDialog { Filter = "GXT files (*.gxt)|*.gxt|All files (*.*)|*.*" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() =>
        {
            gxt = GxtLoader.Load(d.FileName, Encoding.Unicode, true);
            tables.Items.Clear();
            foreach (var t in gxt.Tables) tables.Items.Add(t.Name);
            if (tables.Items.Count > 0) tables.SelectedIndex = 0;
            SetStatus($"Loaded {Path.GetFileName(d.FileName)} — {gxt.GetTotalEntryCount():N0} entries");
            tabs.SelectedIndex = 0;
        });
    }

    void SelectTable()
    {
        if (gxt == null || tables.SelectedItem == null) return;
        table = gxt.Tables.FirstOrDefault(x => x.Name.Equals(tables.SelectedItem.ToString(), StringComparison.OrdinalIgnoreCase));
        RefreshGxt();
    }

    void RefreshGxt()
    {
        gxtGrid.Rows.Clear();
        if (table == null) return;
        string term = filter.Text.Trim();
        foreach (uint hash in table.Keys.OrderBy(x => table.GetKeyName(x) ?? x.ToString("X8")))
        {
            string key = table.GetKeyName(hash) ?? "HASH_" + hash.ToString("X8");
            string value = table.GetValue(hash) ?? "";
            if (term.Length > 0 && !key.Contains(term, StringComparison.OrdinalIgnoreCase) && !value.Contains(term, StringComparison.OrdinalIgnoreCase)) continue;
            int row = gxtGrid.Rows.Add(key, value.Replace("\r", "\\r").Replace("\n", "\\n"));
            gxtGrid.Rows[row].Tag = hash;
        }
        LoadGxtText();
    }

    void LoadGxtText()
    {
        if (table == null || gxtGrid.CurrentRow?.Tag is not uint hash) { gxtText.Clear(); return; }
        gxtText.Text = table.GetValue(hash) ?? "";
    }

    void ApplyGxt()
    {
        if (table == null || gxtGrid.CurrentRow?.Tag is not uint hash) return;
        table.SetValue(hash, gxtText.Text);
        RefreshGxt();
        foreach (DataGridViewRow row in gxtGrid.Rows)
            if (row.Tag is uint h && h == hash) { row.Selected = true; gxtGrid.CurrentCell = row.Cells[0]; break; }
        SetStatus("GXT text updated");
    }

    void AddGxt()
    {
        if (table == null) { MessageBox.Show(this, "Open a GXT and select a table first."); return; }
        string key = Ask("Add GXT entry", "Key (1–8 ASCII characters):")?.Trim().ToUpperInvariant();
        if (string.IsNullOrEmpty(key)) return;
        if (key.Length > 8 || key.Any(c => c > 127 || char.IsControl(c)) || table.ContainsKey(key))
        { MessageBox.Show(this, "Invalid or duplicate key. Use 1–8 ASCII characters."); return; }
        table.SetValue(key, "");
        RefreshGxt();
        foreach (DataGridViewRow row in gxtGrid.Rows)
            if (string.Equals(Convert.ToString(row.Cells[0].Value), key, StringComparison.OrdinalIgnoreCase))
            { row.Selected = true; gxtGrid.CurrentCell = row.Cells[0]; gxtText.Focus(); break; }
    }

    void DeleteGxt()
    {
        if (table == null || gxtGrid.CurrentRow?.Tag is not uint hash) return;
        if (MessageBox.Show(this, "Delete selected GXT entry?", "Confirm", MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes) return;
        table.Remove(hash);
        RefreshGxt();
    }

    void SaveGxt()
    {
        if (gxt == null) { MessageBox.Show(this, "No GXT file is open."); return; }
        using var d = new SaveFileDialog { Filter = "GXT files (*.gxt)|*.gxt", FileName = "edited.gxt" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() => { new GxtFile(gxt.Version, gxt.Tables).Save(d.FileName); SetStatus("GXT saved: " + d.FileName); });
    }

    void OpenScm()
    {
        using var d = new OpenFileDialog { Filter = "SCM / CLEO files (*.scm;*.cs)|*.scm;*.cs|All files (*.*)|*.*" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() =>
        {
            scm = File.ReadAllBytes(d.FileName);
            scmFile = d.FileName;
            scmPage.Maximum = Math.Max(0, (scm.Length - 1) / 256);
            scmPage.Value = 0;
            RefreshScm();
            SetStatus($"Loaded {Path.GetFileName(scmFile)} — {scm.Length:N0} bytes");
            tabs.SelectedIndex = 1;
        });
    }

    void RefreshScm()
    {
        if (scm == null) return;
        loadingScm = true;
        scmGrid.Rows.Clear();
        int start = (int)scmPage.Value * 256;
        var ascii = new StringBuilder();
        for (int r = 0; r < 16 && start + r * 16 < scm.Length; r++)
        {
            int offset = start + r * 16;
            object[] cells = new object[17];
            cells[0] = offset.ToString("X8");
            for (int c = 0; c < 16; c++)
            {
                int p = offset + c;
                cells[c + 1] = p < scm.Length ? scm[p].ToString("X2") : "";
                if (p < scm.Length) ascii.Append(scm[p] is >= 32 and <= 126 ? (char)scm[p] : '.');
            }
            scmGrid.Rows.Add(cells);
            if (offset + 16 < scm.Length) ascii.AppendLine();
        }
        scmAscii.Text = ascii.ToString();
        loadingScm = false;
    }

    void ScmCellChanged(object sender, DataGridViewCellEventArgs e)
    {
        if (loadingScm || scm == null || e.RowIndex < 0 || e.ColumnIndex <= 0) return;
        var row = scmGrid.Rows[e.RowIndex];
        if (!int.TryParse(Convert.ToString(row.Cells[0].Value), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out int offset)) return;
        int pos = offset + e.ColumnIndex - 1;
        if (pos >= 0 && pos < scm.Length && TryParseHexByte(Convert.ToString(row.Cells[e.ColumnIndex].Value), out byte value))
        {
            scm[pos] = value;
            RefreshScm();
        }
    }

    void FindScm()
    {
        if (scm == null) return;
        string query = Ask("Find bytes", "Hex sequence, e.g. 4F 00 01:");
        if (string.IsNullOrWhiteSpace(query)) return;
        var values = new List<byte>();
        foreach (var part in query.Split(new[] { ' ', ',', '-', '\t' }, StringSplitOptions.RemoveEmptyEntries))
        {
            if (!TryParseHexByte(part, out byte b)) { MessageBox.Show(this, "Invalid hexadecimal sequence."); return; }
            values.Add(b);
        }
        if (values.Count == 0) return;
        int found = -1;
        for (int i = 0; i <= scm.Length - values.Count; i++)
        {
            int j = 0;
            while (j < values.Count && scm[i + j] == values[j]) j++;
            if (j == values.Count) { found = i; break; }
        }
        if (found < 0) { MessageBox.Show(this, "Sequence not found."); return; }
        scmPage.Value = found / 256;
        int row = found % 256 / 16;
        int col = found % 16 + 1;
        if (row < scmGrid.Rows.Count) scmGrid.CurrentCell = scmGrid.Rows[row].Cells[col];
        SetStatus($"Found byte sequence at 0x{found:X8}");
    }

    void SaveScm()
    {
        if (scm == null) { MessageBox.Show(this, "No SCM file is open."); return; }
        using var d = new SaveFileDialog { Filter = "SCM files (*.scm)|*.scm|All files (*.*)|*.*", FileName = Path.GetFileName(scmFile ?? "main.scm") };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() => { File.WriteAllBytes(d.FileName, scm); SetStatus("SCM saved: " + d.FileName); });
    }

    void OpenImg()
    {
        using var d = new OpenFileDialog { Filter = "IMG / DIR archives (*.img;*.dir)|*.img;*.dir|All files (*.*)|*.*" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() =>
        {
            var opened = new IMGArchive(d.FileName, IMGArchive.IMGMode.ReadOnly);
            img?.Dispose();
            img = opened;
            imgFile = d.FileName;
            imgItems.Clear();
            foreach (var entry in img.Entries) imgItems.Add(new(entry.Name, entry.Name, entry.SizeInBytes, entry.Offset, entry.Size));
            RefreshImg();
            SetStatus($"Loaded {Path.GetFileName(imgFile)} — {imgItems.Count:N0} entries ({img.Version})");
            tabs.SelectedIndex = 2;
        });
    }

    ImgItem SelectedImg() => imgGrid.CurrentRow?.Tag as ImgItem;

    void RefreshImg()
    {
        imgGrid.Rows.Clear();
        foreach (var item in imgItems.Where(x => !x.Deleted))
        {
            int row = imgGrid.Rows.Add(item.Name, item.Data?.LongLength ?? item.Size, item.Original == null ? "New" : item.Offset.ToString(), item.Data != null || item.Original == null ? "Pending" : item.Blocks.ToString());
            imgGrid.Rows[row].Tag = item;
        }
    }

    void ImportImg()
    {
        if (img == null) { MessageBox.Show(this, "Open an IMG archive first."); return; }
        using var d = new OpenFileDialog { Multiselect = true, Filter = "All files (*.*)|*.*" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() =>
        {
            foreach (string path in d.FileNames)
            {
                string name = Path.GetFileName(path);
                if (name.Length > IMGEntry.MaxNameLength || imgItems.Any(x => !x.Deleted && x.Name.Equals(name, StringComparison.OrdinalIgnoreCase))) throw new InvalidOperationException("Invalid or duplicate IMG entry: " + name);
                byte[] bytes = File.ReadAllBytes(path);
                imgItems.Add(new(null, name, bytes.LongLength, 0, 0) { Data = bytes });
            }
            RefreshImg();
        });
    }

    void ReplaceImg()
    {
        var item = SelectedImg();
        if (item == null) return;
        using var d = new OpenFileDialog { Filter = "All files (*.*)|*.*", FileName = item.Name };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() => { item.Data = File.ReadAllBytes(d.FileName); item.Size = item.Data.LongLength; RefreshImg(); });
    }

    void RenameImg()
    {
        var item = SelectedImg();
        if (item == null) return;
        string name = Ask("Rename IMG entry", "New name (maximum 23 characters):", item.Name)?.Trim();
        if (string.IsNullOrEmpty(name)) return;
        if (name.Length > IMGEntry.MaxNameLength || imgItems.Any(x => !x.Deleted && x != item && x.Name.Equals(name, StringComparison.OrdinalIgnoreCase)))
        { MessageBox.Show(this, "Invalid or duplicate entry name."); return; }
        item.Name = name;
        RefreshImg();
    }

    void DeleteImg()
    {
        var item = SelectedImg();
        if (item == null) return;
        if (MessageBox.Show(this, "Remove this entry when rebuilding the archive?", "Confirm", MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes) return;
        item.Deleted = true;
        RefreshImg();
    }

    byte[] ImgBytes(ImgItem item) => item.Data ?? (item.Original != null ? img.ReadEntryData(item.Original) : throw new InvalidOperationException("Entry data is unavailable."));

    void ExtractImg()
    {
        var item = SelectedImg();
        if (item == null) return;
        using var d = new SaveFileDialog { FileName = item.Name, Filter = "All files (*.*)|*.*" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() => File.WriteAllBytes(d.FileName, ImgBytes(item)));
    }

    void ExtractAllImg()
    {
        if (img == null) return;
        using var d = new FolderBrowserDialog();
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() =>
        {
            Directory.CreateDirectory(d.SelectedPath);
            foreach (var item in imgItems.Where(x => !x.Deleted)) File.WriteAllBytes(Path.Combine(d.SelectedPath, item.Name), ImgBytes(item));
            SetStatus("Extracted IMG archive to " + d.SelectedPath);
        });
    }

    void SaveImg()
    {
        if (img == null) { MessageBox.Show(this, "No IMG archive is open."); return; }
        using var d = new SaveFileDialog { Filter = "IMG archive (*.img)|*.img", FileName = Path.GetFileNameWithoutExtension(imgFile) + "_edited.img" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        Safe(() =>
        {
            var active = imgItems.Where(x => !x.Deleted).ToList();
            var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var item in active)
                if (item.Name.Length == 0 || item.Name.Length > IMGEntry.MaxNameLength || !names.Add(item.Name)) throw new InvalidOperationException("Invalid or duplicate entry name: " + item.Name);
            using (var output = IMGArchive.CreateArchive(d.FileName, img.Version))
            {
                foreach (var item in active) output.AddEntry(item.Name, ImgBytes(item));
                output.Sync();
            }
            string path = d.FileName;
            img.Dispose();
            img = new IMGArchive(path, IMGArchive.IMGMode.ReadOnly);
            imgFile = path;
            imgItems.Clear();
            foreach (var entry in img.Entries) imgItems.Add(new(entry.Name, entry.Name, entry.SizeInBytes, entry.Offset, entry.Size));
            RefreshImg();
            SetStatus("IMG archive rebuilt: " + path);
        });
    }

    void ImgNameChanged(object sender, DataGridViewCellEventArgs e)
    {
        if (e.RowIndex < 0 || imgGrid.Rows[e.RowIndex].Tag is not ImgItem item) return;
        string name = Convert.ToString(imgGrid.Rows[e.RowIndex].Cells[0].Value)?.Trim();
        if (string.IsNullOrEmpty(name) || name.Length > IMGEntry.MaxNameLength || imgItems.Any(x => !x.Deleted && x != item && x.Name.Equals(name, StringComparison.OrdinalIgnoreCase)))
        { MessageBox.Show(this, "Invalid or duplicate IMG entry name."); RefreshImg(); return; }
        item.Name = name;
    }

    static bool TryParseHexByte(string value, out byte result)
    {
        result = 0;
        if (string.IsNullOrWhiteSpace(value)) return false;
        if (!int.TryParse(value.Trim(), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out int parsed) || parsed < 0 || parsed > 255) return false;
        result = (byte)parsed;
        return true;
    }

    static string Ask(string title, string label, string initial = "")
    {
        using var f = new Form { Text = title, ClientSize = new(430, 125), FormBorderStyle = FormBorderStyle.FixedDialog, StartPosition = FormStartPosition.CenterParent, MinimizeBox = false, MaximizeBox = false };
        var l = new Label { Text = label, Left = 12, Top = 12, Width = 400 };
        var t = new TextBox { Left = 12, Top = 38, Width = 405, Text = initial };
        var ok = new Button { Text = "OK", DialogResult = DialogResult.OK, Left = 250, Top = 78, Width = 78 };
        var cancel = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, Left = 338, Top = 78, Width = 78 };
        f.Controls.AddRange(new Control[] { l, t, ok, cancel });
        f.AcceptButton = ok;
        f.CancelButton = cancel;
        return f.ShowDialog() == DialogResult.OK ? t.Text : null;
    }

    void Safe(Action action)
    {
        try { action(); }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "GXT Editor", MessageBoxButtons.OK, MessageBoxIcon.Error); SetStatus("Operation failed: " + ex.GetType().Name); }
    }

    void SetStatus(string value) => status.Text = value;

    sealed class ImgItem(string original, string name, long size, uint offset, uint blocks)
    {
        public string Original { get; } = original;
        public string Name { get; set; } = name;
        public long Size { get; set; } = size;
        public uint Offset { get; } = offset;
        public uint Blocks { get; } = blocks;
        public byte[] Data { get; set; }
        public bool Deleted { get; set; }
    }
}
