using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class ZoomableImageListView : UserControl
{
	private WeakMulticastDelegate _ehItemDrag;

	private WeakMulticastDelegate _ehMouseUp;

	private WeakMulticastDelegate _ehSelectedIndexChanged;

	private static Image _findBMP = null;

	private Dictionary<ZoomableImageListViewItem, Image> _ImageCache = new Dictionary<ZoomableImageListViewItem, Image>();

	private IZoomableImageListViewItemProvider _provider;

	private static SolidBrush _whiteBrush = new SolidBrush(Color.White);

	private IContainer components;

	private ImageList _imageList;

	private Label _lbItems;

	private PictureBox _pbFind;

	private TextBox _tbFilter;

	private TrackBar _tbZoom;

	private DoubleBufferedListView _lvImages;

	public string FilterText
	{
		get
		{
			return _tbFilter.Text;
		}
		set
		{
			_tbFilter.Text = value;
		}
	}

	public ZoomableImageListViewItem SelectedItem
	{
		get
		{
			if (_lvImages.SelectedItems.Count != 0 && _lvImages.SelectedItems.Count <= 1)
			{
				return _lvImages.SelectedItems[0] as ZoomableImageListViewItem;
			}
			return null;
		}
		set
		{
			_lvImages.SelectedItems.Clear();
			if (value != null && value != null && _lvImages.Items.Contains(value))
			{
				int index = _lvImages.Items.IndexOf(value);
				_lvImages.Items[index].Selected = true;
			}
		}
	}

	public int ZoomValue
	{
		get
		{
			return _tbZoom.Value;
		}
		set
		{
			_tbZoom.Value = value;
			_ImageCache.Clear();
			_lvImages.LargeImageList.ImageSize = new Size(value, value);
		}
	}

	public event ItemDragEventHandler ItemDrag
	{
		add
		{
			_ehItemDrag = WeakMulticastDelegate.CombineUnique(_ehItemDrag, value);
		}
		remove
		{
			_ehItemDrag = WeakMulticastDelegate.Remove(_ehItemDrag, value);
		}
	}

	public event MouseEventHandler MouseUpInView
	{
		add
		{
			_ehMouseUp = WeakMulticastDelegate.CombineUnique(_ehMouseUp, value);
		}
		remove
		{
			_ehMouseUp = WeakMulticastDelegate.Remove(_ehMouseUp, value);
		}
	}

	public event EventHandler SelectedIndexChanged
	{
		add
		{
			_ehSelectedIndexChanged = WeakMulticastDelegate.CombineUnique(_ehSelectedIndexChanged, value);
		}
		remove
		{
			_ehSelectedIndexChanged = WeakMulticastDelegate.Remove(_ehSelectedIndexChanged, value);
		}
	}

	public ZoomableImageListView()
	{
		if (!base.DesignMode)
		{
			_findBMP = ResourceHelper.LoadBitmap(GetType(), "Inovance.InoPro.InoControls.Images.Find.bmp");
		}
		InitializeComponent();
		_tbFilter.Text = string.Empty;
		_tbZoom.Value = 100;
		_lvImages.LargeImageList.ImageSize = new Size(100, 100);
		if (!base.DesignMode)
		{
			_pbFind.Image = _findBMP;
		}
	}

	private void _lvImages_SelectedIndexChanged(object sender, EventArgs e)
	{
		SelectedItemChangeEventArgs e2 = new SelectedItemChangeEventArgs(SelectedItem);
		OnSelectedIndexChanged(e2);
	}

	private void _tbFilter_TextChanged(object sender, EventArgs e)
	{
		UpdateProviderItemsForSpecificSizeAndFilter();
	}

	private void _tbZoom_MouseUp(object sender, MouseEventArgs e)
	{
		int value = _tbZoom.Value;
		_ImageCache.Clear();
		_lvImages.LargeImageList.ImageSize = new Size(value, value);
		UpdateProviderItemsForSpecificSizeAndFilter();
	}

	private void _tbZoom_Scroll(object sender, EventArgs e)
	{
		int value = _tbZoom.Value;
		_ImageCache.Clear();
		_lvImages.LargeImageList.ImageSize = new Size(value, value);
	}

	private void Center(ref Rectangle rToAdjust, ref Rectangle rect)
	{
		Point point = new Point(rect.X + rect.Width / 2, rect.Y + rect.Height / 2);
		Rectangle rectangle = new Rectangle(point.X - rToAdjust.Width / 2, point.Y - rToAdjust.Height / 2, rToAdjust.Width, rToAdjust.Height);
		rToAdjust = rectangle;
	}

	private void HandleItemDrag(object sender, ItemDragEventArgs e)
	{
		if (e.Item is ZoomableImageListViewItem item)
		{
			ItemDragEventArgs e2 = new ItemDragEventArgs(e.Button, item);
			OnItemDrag(e2);
		}
	}

	private void HandleMouseUp(object sender, MouseEventArgs e)
	{
		OnMouseUpInView(e);
	}

	private void OnDrawItem(object sender, DrawListViewItemEventArgs e)
	{
		int num = _lvImages.Font.Height;
		if (e.Graphics.MeasureString(e.Item.Text, _lvImages.Font).Width > (float)e.Bounds.Width)
		{
			num *= 2;
		}
		Rectangle rectangle = e.Bounds;
		if (rectangle.Height <= num)
		{
			return;
		}
		rectangle = new Rectangle(e.Bounds.X, e.Bounds.Y, e.Bounds.Width, e.Bounds.Height);
		rectangle.Height = num;
		Rectangle rectangle2 = rectangle;
		Rectangle rect = new Rectangle(e.Bounds.X, e.Bounds.Y, e.Bounds.Width, e.Bounds.Height - num);
		Rectangle rToAdjust = default(Rectangle);
		rectangle2.X += 2;
		rectangle2.Y += rect.Height;
		rectangle2.Width -= 4;
		e.DrawBackground();
		ZoomableImageListViewItem zoomableImageListViewItem = e.Item as ZoomableImageListViewItem;
		Image image = null;
		if (zoomableImageListViewItem != null)
		{
			if (_provider != null && zoomableImageListViewItem.Image == null && _provider is IZoomableImageOnDemandProvider)
			{
				((IZoomableImageOnDemandProvider)_provider).LoadImageFromItem(zoomableImageListViewItem, _tbZoom.Value);
			}
			image = zoomableImageListViewItem.Image;
			if (image != null)
			{
				GraphicsUnit pageUnit = GraphicsUnit.Pixel;
				rToAdjust = Rectangle.Truncate(image.GetBounds(ref pageUnit));
				double num2 = (double)rToAdjust.Width * 1.0 / (double)rect.Width;
				double num3 = (double)rToAdjust.Height * 1.0 / (double)rect.Height;
				if (num2 > num3 && num2 > 1.0)
				{
					rToAdjust.Width = (int)((double)rToAdjust.Width / num2);
					rToAdjust.Height = (int)((double)rToAdjust.Height / num2);
				}
				else if (num3 > num2 && num3 > 1.0)
				{
					rToAdjust.Width = (int)((double)rToAdjust.Width / num3);
					rToAdjust.Height = (int)((double)rToAdjust.Height / num3);
				}
				else if (num2 > 1.0 || num3 > 1.0)
				{
					rToAdjust.Width = (int)((double)rToAdjust.Width / num2);
					rToAdjust.Height = (int)((double)rToAdjust.Height / num3);
				}
				Center(ref rToAdjust, ref rect);
				Image value = image;
				if ((num2 > 1.0 || num3 > 1.0) && !_ImageCache.TryGetValue(zoomableImageListViewItem, out value))
				{
					Bitmap bitmap = new Bitmap(rToAdjust.Width, rToAdjust.Height);
					Graphics graphics = Graphics.FromImage(bitmap);
					graphics.DrawImage(image, 0, 0, rToAdjust.Width, rToAdjust.Height);
					graphics.Dispose();
					value = bitmap;
					_ImageCache.Add(zoomableImageListViewItem, value);
				}
				e.Graphics.DrawImage(value, rToAdjust);
			}
		}
		bool flag = false;
		if ((e.State & ListViewItemStates.Selected) != 0)
		{
			Brush brush = new SolidBrush(Color.FromArgb(128, 51, 153, 255));
			Brush brush2 = new SolidBrush(Color.FromArgb(255, 51, 153, 255));
			if (image != null)
			{
				e.Graphics.FillRectangle(brush, rToAdjust);
			}
			e.Graphics.FillRectangle(brush2, rectangle2);
			flag = true;
		}
		StringFormat format = new StringFormat
		{
			Trimming = StringTrimming.EllipsisCharacter,
			Alignment = StringAlignment.Center,
			LineAlignment = StringAlignment.Far
		};
		e.Graphics.DrawString(e.Item.Text, _lvImages.Font, new SolidBrush(flag ? Color.White : Color.Black), rectangle2, format);
	}

	protected virtual void OnItemDrag(ItemDragEventArgs e)
	{
		if (_ehItemDrag != null)
		{
			object[] args = new object[2] { this, e };
			_ehItemDrag.Invoke(args);
		}
	}

	protected virtual void OnMouseUpInView(MouseEventArgs e)
	{
		if (_ehMouseUp != null)
		{
			object[] args = new object[2] { this, e };
			_ehMouseUp.Invoke(args);
		}
	}

	protected virtual void OnSelectedIndexChanged(SelectedItemChangeEventArgs e)
	{
		if (_ehSelectedIndexChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehSelectedIndexChanged.Invoke(args);
		}
	}

	public void SetZoomableImageListViewItemProvider(IZoomableImageListViewItemProvider provider)
	{
		_provider = provider;
		UpdateProviderItemsForSpecificSizeAndFilter();
		Invalidate(invalidateChildren: true);
	}

	private void UpdateProviderItemsForSpecificSizeAndFilter()
	{
		if (_provider == null)
		{
			return;
		}
		_lvImages.BeginUpdate();
		List<ZoomableImageListViewItem> list = new List<ZoomableImageListViewItem>();
		List<ZoomableImageListViewItem> list2 = new List<ZoomableImageListViewItem>();
		string value = _tbFilter.Text.ToLowerInvariant();
		ZoomableImageListViewItem[] zoomableImageListViewItems = _provider.GetZoomableImageListViewItems(_tbZoom.Value);
		foreach (ZoomableImageListViewItem zoomableImageListViewItem in zoomableImageListViewItems)
		{
			if (string.IsNullOrEmpty(value))
			{
				list.Add(zoomableImageListViewItem);
			}
			else if (zoomableImageListViewItem.Text.ToLowerInvariant().StartsWith(value))
			{
				list.Add(zoomableImageListViewItem);
			}
			else if (zoomableImageListViewItem.Text.ToLowerInvariant().IndexOf(value) >= 0)
			{
				list2.Add(zoomableImageListViewItem);
			}
		}
		_imageList.Images.Clear();
		_lvImages.Items.Clear();
		foreach (ZoomableImageListViewItem item in list)
		{
			_lvImages.Items.Add(item);
		}
		foreach (ZoomableImageListViewItem item2 in list2)
		{
			_lvImages.Items.Add(item2);
		}
		_lbItems.Text = $"{_lvImages.Items.Count} items";
		_lvImages.EndUpdate();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		this._imageList = new System.Windows.Forms.ImageList(this.components);
		this._tbZoom = new System.Windows.Forms.TrackBar();
		this._lbItems = new System.Windows.Forms.Label();
		this._tbFilter = new System.Windows.Forms.TextBox();
		this._pbFind = new System.Windows.Forms.PictureBox();
		this._lvImages = new Inovance.InoPro.InoControls.DoubleBufferedListView();
		this._tbZoom.BeginInit();
		((System.ComponentModel.ISupportInitialize)this._pbFind).BeginInit();
		base.SuspendLayout();
		this._imageList.ColorDepth = System.Windows.Forms.ColorDepth.Depth8Bit;
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(Inovance.InoPro.InoControls.ZoomableImageListView));
		componentResourceManager.ApplyResources(this._imageList, "_imageList");
		this._imageList.TransparentColor = System.Drawing.Color.Transparent;
		componentResourceManager.ApplyResources(this._tbZoom, "_tbZoom");
		this._tbZoom.Maximum = 200;
		this._tbZoom.Minimum = 16;
		this._tbZoom.Name = "_tbZoom";
		this._tbZoom.TickStyle = System.Windows.Forms.TickStyle.None;
		this._tbZoom.Value = 16;
		this._tbZoom.Scroll += new System.EventHandler(_tbZoom_Scroll);
		this._tbZoom.MouseUp += new System.Windows.Forms.MouseEventHandler(_tbZoom_MouseUp);
		componentResourceManager.ApplyResources(this._lbItems, "_lbItems");
		this._lbItems.Name = "_lbItems";
		componentResourceManager.ApplyResources(this._tbFilter, "_tbFilter");
		this._tbFilter.Name = "_tbFilter";
		this._tbFilter.TextChanged += new System.EventHandler(_tbFilter_TextChanged);
		componentResourceManager.ApplyResources(this._pbFind, "_pbFind");
		this._pbFind.Name = "_pbFind";
		this._pbFind.TabStop = false;
		componentResourceManager.ApplyResources(this._lvImages, "_lvImages");
		this._lvImages.LargeImageList = this._imageList;
		this._lvImages.MultiSelect = false;
		this._lvImages.Name = "_lvImages";
		this._lvImages.OwnerDraw = true;
		this._lvImages.UseCompatibleStateImageBehavior = false;
		this._lvImages.DrawItem += new System.Windows.Forms.DrawListViewItemEventHandler(OnDrawItem);
		this._lvImages.ItemDrag += new System.Windows.Forms.ItemDragEventHandler(HandleItemDrag);
		this._lvImages.SelectedIndexChanged += new System.EventHandler(_lvImages_SelectedIndexChanged);
		this._lvImages.MouseUp += new System.Windows.Forms.MouseEventHandler(HandleMouseUp);
		base.Controls.Add(this._tbFilter);
		base.Controls.Add(this._pbFind);
		base.Controls.Add(this._lbItems);
		base.Controls.Add(this._tbZoom);
		base.Controls.Add(this._lvImages);
		base.Name = "ZoomableImageListView";
		componentResourceManager.ApplyResources(this, "$this");
		this._tbZoom.EndInit();
		((System.ComponentModel.ISupportInitialize)this._pbFind).EndInit();
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
