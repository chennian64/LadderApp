using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Text;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Inovance.InoPro.InoLog;
using _3S.CoDeSys.ControlsContrib.Common;
using _3S.CoDeSys.PInvoke;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class IntelliSenseView : Form
{
	private Control _control;

	private IntelliSenseItem[] _items;

	private Point _primaryLocationDropDown;

	private Point _secondaryLocationDropUp;

	private int _nFirstItem;

	private int _nSelectedItem = -1;

	private bool _bTrulySelected;

	private IntPtr _keyboardHookHandle = IntPtr.Zero;

	private IntPtr _mouseHookHandle = IntPtr.Zero;

	private GCHandle _keyboardHookProcHandle;

	private GCHandle _mouseHookProcHandle;

	private IntelliSenseToolTip _toolTip = new IntelliSenseToolTip();

	private int ITEM_HEIGHT = 16;

	private const int MAX_VISIBLE_ITEMS = 10;

	private static Brush s_selectionBrush;

	private static Pen s_selectionPen;

	private static Brush s_highlightBrush;

	private static Brush s_backgroundBrush;

	private static Color s_foreGroundTextColor;

	private static Color s_foreGroundTextColorDecoration;

	private static readonly StringFormat s_stringFormat;

	private static readonly TextFormatFlags s_textFormatFlags;

	private IntellisenseItemProvider _itemProvider;

	private bool _bEnabledScopeFilter;

	private Label labelFilterText;

	private int _currentScopeSelection;

	private Label labelNaviRight;

	private Label labelNaviLeft;

	private Label labelFilter;

	private FlowLayoutPanel flowLayoutPanelFilter;

	private Panel panelFilter;

	private TableLayoutPanel tableLayoutPanelNavi;

	private static readonly int GWL_HWNDPARENT;

	private VScrollBar _scrollBar;

	private ToolTip _itemToolTip = new ToolTip();

	private WeakMulticastDelegate _ehDone;

	private Control Control
	{
		get
		{
			if (_control == null)
			{
				throw new InvalidOperationException("This IntelliSense view has not been initialized yet.");
			}
			return _control;
		}
	}

	public event IntelliSenseEventHandler Done
	{
		add
		{
			_ehDone = WeakMulticastDelegate.CombineUnique(_ehDone, value);
		}
		remove
		{
			_ehDone = WeakMulticastDelegate.Remove(_ehDone, value);
		}
	}

	[DllImport("user32.dll", CharSet = CharSet.Auto)]
	private static extern IntPtr SetWindowLong(IntPtr hWnd, int nIndex, IntPtr pValue);

	public IntelliSenseView()
	{
		InitializeComponent();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.Opaque, value: true);
		SetStyle(ControlStyles.Selectable, value: false);
		SetStyle(ControlStyles.UserPaint, value: true);
	}

	static IntelliSenseView()
	{
		GWL_HWNDPARENT = -8;
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Near;
		s_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		s_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		s_stringFormat.LineAlignment = StringAlignment.Center;
		s_stringFormat.Trimming = StringTrimming.EllipsisCharacter;
		s_textFormatFlags = TextFormatFlags.EndEllipsis | TextFormatFlags.NoClipping | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding;
	}

	public void Initialize(Control control, IntelliSenseItem[] items, ThemeProperties themeProperties = null)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		if (items == null)
		{
			throw new ArgumentNullException("items");
		}
		ITEM_HEIGHT = System.Windows.Forms.TextRenderer.MeasureText("MeasureMe", Font).Height + 3;
		SetWindowLong(base.Handle, GWL_HWNDPARENT, control.Handle);
		_control = control;
		_control.Move += OnControlMove;
		_control.MouseWheel += OnControlMouseWheel;
		_items = new IntelliSenseItem[items.Length];
		Array.Copy(items, _items, _items.Length);
		Array.Sort(_items);
		_toolTip.Owner = this;
		_toolTip.Initialize(control);
		_itemToolTip.ShowAlways = true;
		_itemProvider = new IntellisenseItemProvider(_items, bEnableFiltering: true);
		labelFilter.Text = $"({1}/{1})";
		if (_itemProvider.ScopeCount < 2)
		{
			_bEnabledScopeFilter = false;
		}
		else
		{
			_bEnabledScopeFilter = true;
		}
		InitializeTheme(themeProperties);
	}

	private void InitializeTheme(ThemeProperties themeProperties)
	{
		s_selectionPen = SystemPens.Highlight;
		if (themeProperties == null || !themeProperties.IsInitialized())
		{
			s_selectionBrush = new SolidBrush(ColorHelper.GetVSNetSelectionColor());
			s_foreGroundTextColor = Color.Black;
			s_foreGroundTextColorDecoration = SystemColors.ControlDark;
			s_backgroundBrush = SystemBrushes.Window;
			s_highlightBrush = Brushes.Yellow;
		}
		else
		{
			s_selectionBrush = new SolidBrush(themeProperties.SelectionColor);
			s_foreGroundTextColor = themeProperties.TextForeColor;
			s_foreGroundTextColorDecoration = themeProperties.TextDecorationForeColor;
			s_backgroundBrush = new SolidBrush(themeProperties.TextBackColor);
			s_highlightBrush = new SolidBrush(themeProperties.HighlightColor);
		}
	}

	public void Show(Point location)
	{
		Show(location, 0);
	}

	public void Show(Point location, int maxWidth)
	{
		Show(location, Point.Empty, maxWidth);
	}

	public void Show(Point primaryLocationDropDown, Point secondaryLocationDropUp, int maxWidth)
	{
		_primaryLocationDropDown = primaryLocationDropDown;
		_secondaryLocationDropUp = secondaryLocationDropUp;
		if (!base.Created)
		{
			CreateControl();
			User32.ShowWindow(base.Handle, 8);
		}
		if (!_toolTip.Created)
		{
			_toolTip.CreateControl();
			User32.ShowWindow(_toolTip.Handle, 8);
		}
		int num = Math.Min(_itemProvider.ItemCount, 10);
		base.Height = ITEM_HEIGHT * num + base.DockPadding.Top + base.DockPadding.Bottom;
		if (_bEnabledScopeFilter)
		{
			panelFilter.Visible = true;
			base.Height += panelFilter.Height + panelFilter.Padding.Vertical + 2;
			RefreshNavigation();
		}
		else
		{
			panelFilter.Visible = false;
			base.Height += 2;
		}
		int num2 = 0;
		using (new Font(Font, FontStyle.Italic))
		{
			IntelliSenseItem intelliSenseItem = _itemProvider.GetItemAtIndex(0);
			int num3 = 0;
			foreach (IntelliSenseItem item in _itemProvider.GetEnumerable())
			{
				int num4 = ((!string.IsNullOrEmpty(item.MainText)) ? item.MainText.Length : 0) + ((!string.IsNullOrEmpty(item.DecorationText)) ? item.DecorationText.Length : 0);
				if (num4 > num3)
				{
					num3 = num4;
					intelliSenseItem = item;
				}
			}
			string mainText = intelliSenseItem.MainText;
			if (!string.IsNullOrEmpty(mainText))
			{
				num2 += System.Windows.Forms.TextRenderer.MeasureText(mainText, Font).Width;
				num2 += mainText.Length;
			}
			string decorationText = intelliSenseItem.DecorationText;
			if (!string.IsNullOrEmpty(decorationText))
			{
				num2 += System.Windows.Forms.TextRenderer.MeasureText(decorationText, Font).Width;
				num2 += decorationText.Length;
			}
		}
		if (_bEnabledScopeFilter)
		{
			int num5 = 0;
			int num6 = 0;
			foreach (string registeredScope in _itemProvider.RegisteredScopes)
			{
				if (registeredScope != null)
				{
					num5 += Math.Max(num5, System.Windows.Forms.TextRenderer.MeasureText(registeredScope, Font).Width);
				}
			}
			num6 = num5 + labelNaviLeft.Width + labelNaviLeft.Padding.Horizontal + labelFilter.Width + labelFilter.Padding.Horizontal + labelNaviRight.Width + labelNaviRight.Padding.Horizontal;
			num2 = Math.Max(num2, num6);
		}
		int num7 = num2 + 16 + _scrollBar.Width + base.DockPadding.Left + base.DockPadding.Right;
		if (maxWidth > 0 && num7 > maxWidth)
		{
			num7 = maxWidth;
		}
		base.Width = num7;
		SetLocation();
		RefreshScrollBar();
		User32.HookProc hookProc = OnKeyboardHook;
		_keyboardHookProcHandle = GCHandle.Alloc(hookProc);
		_keyboardHookHandle = User32.SetWindowsHookEx(2, hookProc, IntPtr.Zero, Kernel32.GetCurrentThreadId());
		User32.HookProc hookProc2 = OnMouseHook;
		_mouseHookProcHandle = GCHandle.Alloc(hookProc2);
		_mouseHookHandle = User32.SetWindowsHookEx(7, hookProc2, IntPtr.Zero, Kernel32.GetCurrentThreadId());
		SetSelection(0, bTrulySelected: true);
	}

	private void SetSelection(string searchedText, string selectedText, bool bCaseSensitive)
	{
		if (searchedText == null)
		{
			throw new ArgumentNullException("stText");
		}
		_itemProvider.CheckFilter(searchedText, out var bRefreshControl, _itemProvider.ScopeChanged);
		if (bRefreshControl)
		{
			RefreshScrollBar();
		}
		SetSelection(selectedText, bCaseSensitive, bSelectTruly: true);
		_itemProvider.LastSearchText = searchedText;
		_itemProvider.LastSelectedText = selectedText;
	}

	public void SetAndScrollToSelection(string searchedText, string selectedText, bool bCaseSensitive)
	{
		SetSelection(searchedText, selectedText, bCaseSensitive);
		ScrollToSelection();
	}

	public void SetPreSelection(string stText, bool bCaseSensitive)
	{
		if (stText == null)
		{
			throw new ArgumentNullException("stText");
		}
		SetSelection(stText, bCaseSensitive, bSelectTruly: true);
	}

	private void ScrollTo(int position)
	{
		if (position >= 0 && position <= _scrollBar.Maximum)
		{
			_scrollBar.Value = position;
		}
	}

	private void ScrollToSelection()
	{
		ScrollTo(_nSelectedItem);
	}

	private void SetSelection(string selectionText, bool bCaseSensitive, bool bSelectTruly)
	{
		if (selectionText.Length == 0 || _items == null || _items.Length == 0)
		{
			SetSelection(0, bTrulySelected: false);
			RefreshScrollBar();
			return;
		}
		int num = FindItem(selectionText, bCaseSensitive);
		if (num >= 0)
		{
			SetSelection(num, bSelectTruly);
		}
		else if (selectionText.Length > 0)
		{
			SetSelection(selectionText.Substring(0, selectionText.Length - 1), bCaseSensitive, bSelectTruly: false);
		}
	}

	private int FindItem(string searchText, bool bCaseSensitive)
	{
		int num = _itemProvider.ItemCount - 1;
		int num2 = 0;
		int num3 = num >> 1;
		while (true)
		{
			string text = _itemProvider.GetItemAtIndex(num3).MainText ?? string.Empty;
			if (text.Length >= searchText.Length && string.Compare(text, 0, searchText, 0, searchText.Length, !bCaseSensitive) == 0)
			{
				int num4 = -1;
				for (int num5 = num3; num5 >= 0; num5--)
				{
					text = _itemProvider.GetItemAtIndex(num5).MainText ?? string.Empty;
					if (text.Length < searchText.Length || string.Compare(text, 0, searchText, 0, searchText.Length, !bCaseSensitive) != 0)
					{
						num4 = num5;
						break;
					}
				}
				return num4 + 1;
			}
			if (string.Compare(text, searchText, !bCaseSensitive) > 0)
			{
				num = num3 - 1;
			}
			else
			{
				num2 = num3 + 1;
			}
			if (num < num2)
			{
				break;
			}
			num3 = num + num2 >> 1;
		}
		return -1;
	}

	public void ShowSelectedAndSearchedItemAsPossible()
	{
		int num = FindItem(_itemProvider.LastSearchText, bCaseSensitive: false);
		if (num >= 0 && _nSelectedItem - num <= 10)
		{
			ScrollTo(Math.Min(num, _nSelectedItem));
		}
	}

	public void ChangeScopeSelection(bool bToRight)
	{
		if (_itemProvider != null)
		{
			if (bToRight)
			{
				_currentScopeSelection = Math.Min(_itemProvider.ScopeCount - 1, _currentScopeSelection + 1);
			}
			else
			{
				_currentScopeSelection = Math.Max(0, _currentScopeSelection - 1);
			}
			_itemProvider.UpdateScopeFilter(_currentScopeSelection);
			RefreshNavigation();
			SetSelection(_itemProvider.LastSearchText, _itemProvider.LastSelectedText, bCaseSensitive: false);
		}
	}

	private void RefreshNavigation()
	{
		if (_bEnabledScopeFilter)
		{
			labelFilterText.Text = _itemProvider.CurrentScopeName();
			_itemProvider.DetermineNavigation(out var bLeft, out var bRight, out var currentItemCounter);
			if (bLeft)
			{
				labelNaviLeft.ForeColor = SystemColors.ControlText;
			}
			else
			{
				labelNaviLeft.ForeColor = labelNaviRight.BackColor;
			}
			if (bRight)
			{
				labelNaviRight.ForeColor = SystemColors.ControlText;
			}
			else
			{
				labelNaviRight.ForeColor = labelNaviRight.BackColor;
			}
			labelFilter.Text = $"({currentItemCounter}/{_itemProvider.ScopeCount})";
		}
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		try
		{
			base.OnMouseDown(e);
			if (e.Button == MouseButtons.Left)
			{
				Rectangle rectangle = new Rectangle(base.DockPadding.Left, base.DockPadding.Right, base.Width - base.DockPadding.Right - base.DockPadding.Left, base.Height - base.DockPadding.Bottom - base.DockPadding.Top);
				if (rectangle.Contains(e.X, e.Y))
				{
					int nSelectedItem = _nFirstItem + (e.Y - rectangle.Top) / ITEM_HEIGHT;
					SetSelection(nSelectedItem, bTrulySelected: true);
					if (e.Clicks == 2 && _nSelectedItem >= 0 && _nSelectedItem < _itemProvider.ItemCount && _bTrulySelected)
					{
						Close();
						OnDone(new IntelliSenseEventArgs(_itemProvider.GetItemAtIndex(_nSelectedItem)));
					}
				}
			}
			Control.Focus();
		}
		catch (Exception ex)
		{
			Log.Error(ex.Message + "\r\n" + ex.StackTrace);
		}
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		try
		{
			Rectangle rectangle = new Rectangle(base.DockPadding.Left, base.DockPadding.Right, base.Width - base.DockPadding.Right - base.DockPadding.Left, base.Height - base.DockPadding.Bottom - base.DockPadding.Top);
			if (rectangle.Contains(e.X, e.Y))
			{
				int num = _nFirstItem + (e.Y - rectangle.Top) / ITEM_HEIGHT;
				if (num >= _itemProvider.ItemCount)
				{
					num = _itemProvider.ItemCount - 1;
				}
				IntelliSenseItem itemAtIndex = _itemProvider.GetItemAtIndex(num);
				int num2 = 0;
				string mainText = itemAtIndex.MainText;
				if (!string.IsNullOrEmpty(mainText))
				{
					num2 += System.Windows.Forms.TextRenderer.MeasureText(mainText, Font).Width;
					num2 += mainText.Length;
				}
				string decorationText = itemAtIndex.DecorationText;
				if (!string.IsNullOrEmpty(decorationText))
				{
					using (Font font = new Font(Font, FontStyle.Italic))
					{
						num2 += System.Windows.Forms.TextRenderer.MeasureText(decorationText, font).Width;
					}
					num2 += decorationText.Length;
				}
				if (num2 > base.Width - 24)
				{
					if (!string.IsNullOrEmpty(decorationText))
					{
						_itemToolTip.SetToolTip(this, mainText + "    " + decorationText);
					}
					else
					{
						_itemToolTip.SetToolTip(this, mainText ?? "");
					}
				}
				else
				{
					_itemToolTip.Hide(this);
				}
			}
			else
			{
				_itemToolTip.Hide(this);
			}
		}
		catch
		{
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		e.Graphics.FillRectangle(SystemBrushes.Control, 0, 0, base.Width, base.Height);
		ControlPaint.DrawBorder3D(e.Graphics, 0, 0, base.Width, base.Height, Border3DStyle.Raised);
		e.Graphics.FillRectangle(s_backgroundBrush, base.DockPadding.Left, base.DockPadding.Top, base.Width - base.DockPadding.Left - base.DockPadding.Right, base.Height - base.DockPadding.Top - base.DockPadding.Bottom);
		int num = Math.Min(_itemProvider.ItemCount, 10);
		int num2 = base.Width - _scrollBar.Width - base.DockPadding.Left - base.DockPadding.Right;
		for (int i = _nFirstItem; i < _nFirstItem + num && i < _itemProvider.ItemCount; i++)
		{
			Rectangle rectangle = new Rectangle(base.DockPadding.Left + ITEM_HEIGHT + 4, (i - _nFirstItem) * ITEM_HEIGHT + base.DockPadding.Top, num2 - 17, ITEM_HEIGHT);
			if (i == _nSelectedItem)
			{
				Rectangle rect = new Rectangle(rectangle.X - 2, rectangle.Y, rectangle.Width + 2, ITEM_HEIGHT);
				if (_bTrulySelected)
				{
					e.Graphics.FillRectangle(s_selectionBrush, rect);
				}
				e.Graphics.DrawRectangle(s_selectionPen, rect);
			}
			IntelliSenseItem itemAtIndex = _itemProvider.GetItemAtIndex(i);
			if (itemAtIndex.Icon != null)
			{
				Rectangle targetRect = new Rectangle(base.DockPadding.Left, (i - _nFirstItem) * ITEM_HEIGHT + base.DockPadding.Top, ITEM_HEIGHT, ITEM_HEIGHT);
				e.Graphics.DrawIcon(itemAtIndex.Icon, targetRect);
			}
			if (itemAtIndex.MainText != null)
			{
				_itemProvider.HighlightSearchString(i, Font, rectangle, s_textFormatFlags, e.Graphics, s_highlightBrush);
				string mainText = itemAtIndex.MainText;
				System.Windows.Forms.TextRenderer.DrawText(e.Graphics, mainText, Font, rectangle, s_foreGroundTextColor, s_textFormatFlags);
				int num3 = System.Windows.Forms.TextRenderer.MeasureText(e.Graphics, mainText, Font, rectangle.Size, s_textFormatFlags).Width;
				num3 += itemAtIndex.MainText.Length;
				rectangle.X += num3;
				rectangle.Width -= num3;
			}
			if (itemAtIndex.DecorationText != null)
			{
				using Font font = new Font(Font, FontStyle.Italic);
				System.Windows.Forms.TextRenderer.DrawText(e.Graphics, itemAtIndex.DecorationText, font, rectangle, s_foreGroundTextColorDecoration, s_textFormatFlags);
			}
		}
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		_control.Move -= OnControlMove;
		_control.MouseWheel -= OnControlMouseWheel;
		if (_keyboardHookHandle != IntPtr.Zero)
		{
			User32.UnhookWindowsHookEx(_keyboardHookHandle);
			_keyboardHookProcHandle.Free();
			_keyboardHookHandle = IntPtr.Zero;
		}
		if (_mouseHookHandle != IntPtr.Zero)
		{
			User32.UnhookWindowsHookEx(_mouseHookHandle);
			_mouseHookProcHandle.Free();
			_mouseHookHandle = IntPtr.Zero;
		}
		base.OnHandleDestroyed(e);
	}

	private void SetLocation()
	{
		Point location = _control.PointToScreen(_primaryLocationDropDown);
		if (location.X + base.Width > Screen.PrimaryScreen.WorkingArea.Width)
		{
			location.X -= base.Width;
		}
		if (location.Y + base.Height > Screen.PrimaryScreen.WorkingArea.Height)
		{
			if (_secondaryLocationDropUp == Point.Empty)
			{
				location.Y -= base.Height + 50;
			}
			else
			{
				location.Y = _control.PointToScreen(_secondaryLocationDropUp).Y - base.Height;
			}
		}
		base.Location = location;
	}

	private void SetSelection(int nSelectedItem, bool bTrulySelected)
	{
		if (nSelectedItem < 0)
		{
			nSelectedItem = 0;
		}
		if (nSelectedItem >= _itemProvider.ItemCount)
		{
			nSelectedItem = _itemProvider.ItemCount - 1;
		}
		if (_itemProvider.IsFilterActive && nSelectedItem == _nSelectedItem)
		{
			Invalidate();
		}
		if (nSelectedItem == _nSelectedItem && bTrulySelected == _bTrulySelected)
		{
			string plainText = GetPlainText(_itemProvider.GetItemAtIndex(_nSelectedItem).Description);
			_toolTip.SetToolTip(plainText);
			return;
		}
		_nSelectedItem = nSelectedItem;
		_bTrulySelected = bTrulySelected;
		if (_nSelectedItem >= _nFirstItem + 10)
		{
			int num = _nSelectedItem - 10 + 1;
			if (num > _scrollBar.Maximum)
			{
				_scrollBar.Value = _scrollBar.Maximum;
			}
			else
			{
				_scrollBar.Value = num;
			}
		}
		else if (_nSelectedItem < _nFirstItem)
		{
			_scrollBar.Value = Math.Max(0, _nSelectedItem);
		}
		Invalidate();
		if (_nSelectedItem >= 0 && _nSelectedItem < _itemProvider.ItemCount)
		{
			string plainText2 = GetPlainText(_itemProvider.GetItemAtIndex(_nSelectedItem).Description);
			_toolTip.SetToolTip(plainText2);
		}
		else
		{
			_toolTip.SetToolTip(string.Empty);
		}
	}

	private string GetPlainText(string comment)
	{
		string text = Regex.Replace(comment ?? string.Empty, "<.*?>", string.Empty);
		bool num = comment != text;
		comment = text;
		if (num)
		{
			StringBuilder stringBuilder = new StringBuilder();
			using (StringReader stringReader = new StringReader(comment))
			{
				string text2;
				while ((text2 = stringReader.ReadLine()) != null)
				{
					text2 = text2.Trim();
					while (text2.Contains("  "))
					{
						text2 = text2.Replace("  ", " ");
					}
					if (text2.Length > 0)
					{
						stringBuilder.AppendLine(text2);
					}
				}
			}
			comment = stringBuilder.ToString();
		}
		List<string> list = (from line in Regex.Split(comment, "\r\n|\r|\n")
			select line.Trim().Replace("\t", "    ")).ToList();
		int charsPerLine = _toolTip.CharsPerLine;
		int num2 = 0;
		bool flag = false;
		bool flag2 = false;
		while (num2 < list.Count)
		{
			if (num2 > 20)
			{
				flag2 = true;
				break;
			}
			string text3 = list[num2];
			if (!flag && string.IsNullOrEmpty(text3))
			{
				list.RemoveAt(num2);
				continue;
			}
			flag = true;
			if (text3.Length > charsPerLine)
			{
				int num3 = text3.Substring(0, charsPerLine).LastIndexOf(' ');
				if (num3++ < 0)
				{
					num3 = charsPerLine;
				}
				list[num2] = text3.Substring(0, num3);
				if (num2 > list.Count)
				{
					list.Add(text3.Substring(num3));
				}
				else
				{
					list.Insert(num2 + 1, text3.Substring(num3));
				}
			}
			num2++;
		}
		comment = string.Join("\n", list.ToArray(), 0, num2);
		if (flag2)
		{
			comment = comment.Substring(0, comment.Length - 6) + " [...]";
		}
		return comment;
	}

	private IntPtr OnKeyboardHook(int nCode, IntPtr wParam, IntPtr lParam)
	{
		if (nCode == 0)
		{
			Keys keyData = (Keys)((int)wParam.ToInt64() | (int)Control.ModifierKeys);
			if (HandleKeyboardMessage(keyData, lParam.ToInt64()))
			{
				return (IntPtr)1;
			}
		}
		return User32.CallNextHookEx(_keyboardHookHandle, nCode, wParam, lParam);
	}

	private IntPtr OnMouseHook(int nCode, IntPtr wParam, IntPtr lParam)
	{
		if (nCode == 0 && HandleMouseMessage(((MOUSEHOOKSTRUCT)Marshal.PtrToStructure(lParam, typeof(MOUSEHOOKSTRUCT))).hwnd))
		{
			return (IntPtr)1;
		}
		return User32.CallNextHookEx(_mouseHookHandle, nCode, wParam, lParam);
	}

	private bool HandleKeyboardMessage(Keys keyData, long nFlags)
	{
		if ((nFlags & 0x80000000u) == 0L)
		{
			switch (keyData)
			{
			case Keys.Up:
				if (!_bTrulySelected)
				{
					SetSelection(_nSelectedItem, bTrulySelected: true);
				}
				else
				{
					SetSelection(_nSelectedItem - 1, bTrulySelected: true);
				}
				return true;
			case Keys.Down:
				if (!_bTrulySelected)
				{
					SetSelection(_nSelectedItem, bTrulySelected: true);
				}
				else
				{
					SetSelection(_nSelectedItem + 1, bTrulySelected: true);
				}
				return true;
			case Keys.Prior:
				SetSelection(_nSelectedItem - 10 + 1, bTrulySelected: true);
				return true;
			case Keys.Next:
				SetSelection(_nSelectedItem + 10 - 1, bTrulySelected: true);
				return true;
			case Keys.Home:
				SetSelection(0, bTrulySelected: true);
				return true;
			case Keys.End:
				SetSelection(_itemProvider.ItemCount - 1, bTrulySelected: true);
				return true;
			case Keys.Back:
			{
				string lastSearchText = _itemProvider.LastSearchText;
				if (lastSearchText.Length > 1)
				{
					string text = lastSearchText.Substring(0, lastSearchText.Length - 1);
					SetSelection(text, text, bCaseSensitive: false);
				}
				return false;
			}
			case Keys.Left:
				if (_bEnabledScopeFilter)
				{
					ChangeScopeSelection(bToRight: false);
					return true;
				}
				return false;
			case Keys.Right:
				if (_bEnabledScopeFilter)
				{
					ChangeScopeSelection(bToRight: true);
					return true;
				}
				return false;
			case Keys.Escape:
				Close(bEscape: true);
				return true;
			case Keys.Tab:
			case Keys.Return:
				return Close(bEscape: false);
			case Keys.OemSemicolon:
				return Close(";");
			}
		}
		return false;
	}

	public bool Close(string addedInsertionText)
	{
		Close();
		IntelliSenseItem intelliSenseItem = null;
		if (_nSelectedItem >= 0 && _nSelectedItem < _itemProvider.ItemCount && _bTrulySelected)
		{
			intelliSenseItem = _itemProvider.GetItemAtIndex(_nSelectedItem);
			if (intelliSenseItem != null && !string.IsNullOrEmpty(addedInsertionText))
			{
				intelliSenseItem.AppendInsertionText(addedInsertionText);
			}
		}
		OnDone(new IntelliSenseEventArgs(intelliSenseItem));
		return intelliSenseItem != null;
	}

	public bool Close(bool bEscape)
	{
		Close();
		IntelliSenseItem intelliSenseItem = null;
		try
		{
			if (!bEscape && _nSelectedItem >= 0 && _nSelectedItem < _itemProvider.ItemCount && _bTrulySelected)
			{
				intelliSenseItem = _itemProvider.GetItemAtIndex(_nSelectedItem);
			}
			OnDone(new IntelliSenseEventArgs(intelliSenseItem));
		}
		catch (Exception ex)
		{
			Log.Error(ex.Message + "\r\n" + ex.StackTrace);
		}
		return intelliSenseItem != null;
	}

	private bool HandleMouseMessage(IntPtr hWnd)
	{
		if ((Control.MouseButtons == MouseButtons.Left || Control.MouseButtons == MouseButtons.Right) && hWnd != base.Handle && hWnd != _scrollBar.Handle && hWnd != _toolTip.Handle)
		{
			Close();
			OnDone(new IntelliSenseEventArgs(null));
		}
		return false;
	}

	protected virtual void OnDone(IntelliSenseEventArgs e)
	{
		if (_ehDone != null)
		{
			_ehDone.InvokeSafe(this, e);
		}
	}

	private void InitializeComponent()
	{
		this._scrollBar = new System.Windows.Forms.VScrollBar();
		this.labelFilterText = new System.Windows.Forms.Label();
		this.labelFilter = new System.Windows.Forms.Label();
		this.labelNaviRight = new System.Windows.Forms.Label();
		this.labelNaviLeft = new System.Windows.Forms.Label();
		this.flowLayoutPanelFilter = new System.Windows.Forms.FlowLayoutPanel();
		this.panelFilter = new System.Windows.Forms.Panel();
		this.tableLayoutPanelNavi = new System.Windows.Forms.TableLayoutPanel();
		this.flowLayoutPanelFilter.SuspendLayout();
		this.panelFilter.SuspendLayout();
		this.tableLayoutPanelNavi.SuspendLayout();
		base.SuspendLayout();
		this._scrollBar.Dock = System.Windows.Forms.DockStyle.Right;
		this._scrollBar.Location = new System.Drawing.Point(179, 4);
		this._scrollBar.Name = "_scrollBar";
		this._scrollBar.Size = new System.Drawing.Size(17, 142);
		this._scrollBar.TabIndex = 0;
		this._scrollBar.Scroll += new System.Windows.Forms.ScrollEventHandler(OnScrollBarScroll);
		this._scrollBar.ValueChanged += new System.EventHandler(OnScrollBarValueChanged);
		this.labelFilterText.AutoSize = true;
		this.labelFilterText.Dock = System.Windows.Forms.DockStyle.Fill;
		this.labelFilterText.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Bold | System.Drawing.FontStyle.Italic, System.Drawing.GraphicsUnit.Point, 0);
		this.labelFilterText.Location = new System.Drawing.Point(9, 0);
		this.labelFilterText.Name = "labelFilterText";
		this.labelFilterText.Padding = new System.Windows.Forms.Padding(3, 0, 0, 0);
		this.labelFilterText.Size = new System.Drawing.Size(3, 13);
		this.labelFilterText.TabIndex = 1;
		this.labelFilterText.TextAlign = System.Drawing.ContentAlignment.MiddleCenter;
		this.labelFilter.AutoSize = true;
		this.labelFilter.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		this.labelFilter.Location = new System.Drawing.Point(3, 0);
		this.labelFilter.Name = "labelFilter";
		this.labelFilter.Size = new System.Drawing.Size(0, 13);
		this.labelFilter.TabIndex = 6;
		this.labelFilter.TextAlign = System.Drawing.ContentAlignment.MiddleCenter;
		this.labelNaviRight.AutoSize = true;
		this.labelNaviRight.Dock = System.Windows.Forms.DockStyle.Right;
		this.labelNaviRight.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Bold, System.Drawing.GraphicsUnit.Point, 0);
		this.labelNaviRight.Location = new System.Drawing.Point(138, 0);
		this.labelNaviRight.Name = "labelNaviRight";
		this.labelNaviRight.Size = new System.Drawing.Size(34, 13);
		this.labelNaviRight.TabIndex = 4;
		this.labelNaviRight.Text = "==>";
		this.labelNaviRight.TextAlign = System.Drawing.ContentAlignment.MiddleCenter;
		this.labelNaviLeft.AutoSize = true;
		this.labelNaviLeft.Dock = System.Windows.Forms.DockStyle.Left;
		this.labelNaviLeft.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Bold, System.Drawing.GraphicsUnit.Point, 0);
		this.labelNaviLeft.Location = new System.Drawing.Point(3, 0);
		this.labelNaviLeft.Name = "labelNaviLeft";
		this.labelNaviLeft.Size = new System.Drawing.Size(34, 13);
		this.labelNaviLeft.TabIndex = 5;
		this.labelNaviLeft.Text = "<==";
		this.labelNaviLeft.TextAlign = System.Drawing.ContentAlignment.MiddleCenter;
		this.flowLayoutPanelFilter.AutoSize = true;
		this.flowLayoutPanelFilter.Controls.Add(this.labelFilter);
		this.flowLayoutPanelFilter.Controls.Add(this.labelFilterText);
		this.flowLayoutPanelFilter.Dock = System.Windows.Forms.DockStyle.Fill;
		this.flowLayoutPanelFilter.Location = new System.Drawing.Point(43, 0);
		this.flowLayoutPanelFilter.Margin = new System.Windows.Forms.Padding(3, 0, 3, 0);
		this.flowLayoutPanelFilter.Name = "flowLayoutPanelFilter";
		this.flowLayoutPanelFilter.Size = new System.Drawing.Size(15, 13);
		this.flowLayoutPanelFilter.TabIndex = 3;
		this.panelFilter.AutoSize = true;
		this.panelFilter.Controls.Add(this.tableLayoutPanelNavi);
		this.panelFilter.Dock = System.Windows.Forms.DockStyle.Bottom;
		this.panelFilter.Location = new System.Drawing.Point(4, 133);
		this.panelFilter.Name = "panelFilter";
		this.panelFilter.Size = new System.Drawing.Size(175, 13);
		this.panelFilter.TabIndex = 4;
		this.tableLayoutPanelNavi.AutoSize = true;
		this.tableLayoutPanelNavi.ColumnCount = 3;
		this.tableLayoutPanelNavi.ColumnStyles.Add(new System.Windows.Forms.ColumnStyle());
		this.tableLayoutPanelNavi.ColumnStyles.Add(new System.Windows.Forms.ColumnStyle());
		this.tableLayoutPanelNavi.ColumnStyles.Add(new System.Windows.Forms.ColumnStyle());
		this.tableLayoutPanelNavi.Controls.Add(this.flowLayoutPanelFilter, 1, 0);
		this.tableLayoutPanelNavi.Controls.Add(this.labelNaviLeft, 0, 0);
		this.tableLayoutPanelNavi.Controls.Add(this.labelNaviRight, 2, 0);
		this.tableLayoutPanelNavi.Dock = System.Windows.Forms.DockStyle.Fill;
		this.tableLayoutPanelNavi.GrowStyle = System.Windows.Forms.TableLayoutPanelGrowStyle.FixedSize;
		this.tableLayoutPanelNavi.Location = new System.Drawing.Point(0, 0);
		this.tableLayoutPanelNavi.Margin = new System.Windows.Forms.Padding(0);
		this.tableLayoutPanelNavi.Name = "tableLayoutPanelNavi";
		this.tableLayoutPanelNavi.RowCount = 1;
		this.tableLayoutPanelNavi.RowStyles.Add(new System.Windows.Forms.RowStyle(System.Windows.Forms.SizeType.Percent, 100f));
		this.tableLayoutPanelNavi.Size = new System.Drawing.Size(175, 13);
		this.tableLayoutPanelNavi.TabIndex = 5;
		base.AutoScaleDimensions = new System.Drawing.SizeF(6f, 13f);
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.ClientSize = new System.Drawing.Size(200, 150);
		base.Controls.Add(this.panelFilter);
		base.Controls.Add(this._scrollBar);
		this.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.None;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "IntelliSenseView";
		base.Padding = new System.Windows.Forms.Padding(4);
		base.ShowInTaskbar = false;
		this.Text = "IntelliSenseView";
		this.flowLayoutPanelFilter.ResumeLayout(false);
		this.flowLayoutPanelFilter.PerformLayout();
		this.panelFilter.ResumeLayout(false);
		this.panelFilter.PerformLayout();
		this.tableLayoutPanelNavi.ResumeLayout(false);
		this.tableLayoutPanelNavi.PerformLayout();
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void OnScrollBarScroll(object sender, ScrollEventArgs e)
	{
		Control.Focus();
		_nFirstItem = _scrollBar.Value;
		Invalidate();
	}

	private void OnControlMove(object sender, EventArgs e)
	{
		SetLocation();
	}

	private void OnControlMouseWheel(object sender, MouseEventArgs e)
	{
		try
		{
			int num = Math.Sign(e.Delta);
			if (num < 0)
			{
				for (int i = 0; i < -num; i++)
				{
					if (_scrollBar.Value >= _scrollBar.Maximum)
					{
						break;
					}
					_scrollBar.Value++;
				}
			}
			else
			{
				for (int j = 0; j < num; j++)
				{
					if (_scrollBar.Value <= 0)
					{
						break;
					}
					_scrollBar.Value--;
				}
			}
			if (e is HandledMouseEventArgs)
			{
				((HandledMouseEventArgs)e).Handled = true;
			}
		}
		catch
		{
		}
	}

	private void ScrollDownLine()
	{
		if (!_bTrulySelected)
		{
			SetSelection(_nSelectedItem, bTrulySelected: true);
		}
		else
		{
			SetSelection(_nSelectedItem + 1, bTrulySelected: true);
		}
	}

	private void ScrollUpLine()
	{
		if (!_bTrulySelected)
		{
			SetSelection(_nSelectedItem, bTrulySelected: true);
		}
		else
		{
			SetSelection(_nSelectedItem - 1, bTrulySelected: true);
		}
	}

	private void OnScrollBarValueChanged(object sender, EventArgs e)
	{
		Control.Focus();
		if (_itemProvider.ItemCount <= 10)
		{
			_nFirstItem = _scrollBar.Minimum;
		}
		else if (_scrollBar.Value + 10 > _scrollBar.Maximum)
		{
			_nFirstItem = _scrollBar.Maximum + 1 - 10;
		}
		else
		{
			_nFirstItem = _scrollBar.Value;
		}
		Invalidate();
	}

	private void RefreshScrollBar()
	{
		if (_itemProvider.ItemCount > 10)
		{
			if (!_scrollBar.Visible)
			{
				_scrollBar.Show();
			}
			_scrollBar.Minimum = 0;
			_scrollBar.Maximum = _itemProvider.ItemCount - 1;
		}
		else
		{
			_scrollBar.Hide();
		}
		Invalidate();
	}
}
