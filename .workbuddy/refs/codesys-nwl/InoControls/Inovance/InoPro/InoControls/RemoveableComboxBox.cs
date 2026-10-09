using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class RemoveableComboxBox : ComboBox
{
	public class ComboBoxImageClickArgs : EventArgs
	{
		public int ClickItemIndex { get; private set; }

		public ComboBoxImageClickArgs(int nClickItemIndex)
		{
			ClickItemIndex = nClickItemIndex;
		}
	}

	private struct RECT
	{
		public int left;

		public int top;

		public int right;

		public int bottom;
	}

	private struct COMBOBOXINFO
	{
		public int cbSize;

		public RECT rcItem;

		public RECT rcButton;

		public int stateButton;

		public IntPtr hwndCombo;

		public IntPtr hwndItem;

		public IntPtr hwndList;
	}

	public class DropDownWindow : NativeWindow
	{
		private const int WM_LBUTTONUP = 514;

		private const int WM_KEYUP = 257;

		public event MouseEventHandler MouseUp;

		protected override void WndProc(ref Message m)
		{
			base.WndProc(ref m);
			if (m.Msg == 514)
			{
				int x = m.LParam.ToInt32() & 0xFF;
				int y = m.LParam.ToInt32() >> 16;
				if (this.MouseUp != null)
				{
					this.MouseUp(null, new MouseEventArgs(MouseButtons.Left, 1, x, y, 0));
				}
			}
		}
	}

	private static Icon s_RemoveItemImage = ResourceHelper.LoadIcon(typeof(RemoveableComboxBox), "Inovance.InoPro.InoControls.Images.EditDelete.ico");

	private Dictionary<int, Rectangle> _itemIconPositonTable = new Dictionary<int, Rectangle>();

	private bool _bInit;

	private IntPtr _dropDownHwnd;

	private DropDownWindow _customizedDropDownWnd = new DropDownWindow();

	public EventHandler<ComboBoxImageClickArgs> ComboBoxImageClick;

	[DllImport("user32")]
	private static extern int GetComboBoxInfo(IntPtr hwnd, out COMBOBOXINFO comboInfo);

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		COMBOBOXINFO comboInfo = default(COMBOBOXINFO);
		comboInfo.cbSize = Marshal.SizeOf(comboInfo);
		GetComboBoxInfo(base.Handle, out comboInfo);
		_dropDownHwnd = comboInfo.hwndList;
		base.DrawMode = DrawMode.OwnerDrawFixed;
		base.DrawItem += OnDrawItem;
		_bInit = false;
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.DrawItem -= OnDrawItem;
		_customizedDropDownWnd.MouseUp -= comboListMouseUp;
		base.OnHandleDestroyed(e);
	}

	protected void OnDrawItem(object sender, DrawItemEventArgs e)
	{
		if ((e.State & DrawItemState.Selected) != 0)
		{
			LinearGradientBrush brush = new LinearGradientBrush(e.Bounds, Color.FromArgb(255, 251, 237), Color.FromArgb(255, 236, 181), LinearGradientMode.Vertical);
			Rectangle rect = new Rectangle(0, e.Bounds.Y, e.Bounds.Width, e.Bounds.Height - 2);
			e.Graphics.FillRectangle(brush, rect);
			Pen pen = new Pen(Color.FromArgb(229, 195, 101));
			e.Graphics.DrawRectangle(pen, rect);
		}
		else
		{
			SolidBrush brush2 = new SolidBrush(Color.FromArgb(217, 223, 230));
			e.Graphics.FillRectangle(brush2, e.Bounds);
		}
		Rectangle rectangle = new Rectangle(e.Bounds.Width - 18, e.Bounds.Y, 15, 15);
		if ((e.State & DrawItemState.Selected) != 0)
		{
			e.Graphics.DrawIcon(s_RemoveItemImage, rectangle);
		}
		string s = string.Empty;
		if (e.Index >= 0)
		{
			_itemIconPositonTable[e.Index] = rectangle;
			s = base.Items[e.Index].ToString();
		}
		Rectangle rectangle2 = new Rectangle(0, rectangle.Y, e.Bounds.Width - rectangle.Width, e.Bounds.Height + 2);
		StringFormat stringFormat = new StringFormat();
		stringFormat.LineAlignment = StringAlignment.Near;
		stringFormat.Alignment = StringAlignment.Near;
		stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		stringFormat.Trimming = StringTrimming.EllipsisCharacter;
		e.Graphics.DrawString(s, Font, Brushes.Black, rectangle2, stringFormat);
	}

	protected override void OnDropDown(EventArgs e)
	{
		base.OnDropDown(e);
		if (!_bInit)
		{
			_customizedDropDownWnd.MouseUp += comboListMouseUp;
			_customizedDropDownWnd.AssignHandle(_dropDownHwnd);
			_bInit = true;
		}
	}

	private void comboListMouseUp(object sender, MouseEventArgs e)
	{
		foreach (KeyValuePair<int, Rectangle> item in _itemIconPositonTable)
		{
			if (item.Value.Contains(e.Location) && ComboBoxImageClick != null)
			{
				_itemIconPositonTable.Clear();
				ComboBoxImageClick(this, new ComboBoxImageClickArgs(item.Key));
				break;
			}
		}
	}
}
