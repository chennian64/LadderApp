using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ZoomableImageListViewItem : ListViewItem
{
	private Image _image;

	private object _tag;

	private string _text;

	public Image Image
	{
		get
		{
			return _image;
		}
		set
		{
			_image = value;
		}
	}

	public ZoomableImageListViewItem(object tag, string text, Image image)
		: base(text)
	{
		_tag = tag;
		_text = text;
		_image = image;
		base.Tag = tag;
	}
}
