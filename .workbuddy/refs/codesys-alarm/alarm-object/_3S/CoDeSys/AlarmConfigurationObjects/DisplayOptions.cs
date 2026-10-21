using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{74597755-018F-4257-A457-2C597F62CF72}")]
[StorageVersion("3.4.3.0")]
internal sealed class DisplayOptions : GenericObject2, IDisplayOptions
{
	[DefaultSerialization("FontName")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stFontName;

	[DefaultSerialization("FontSize")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private float _fFontSize;

	[DefaultSerialization("FontStyleFlags")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private FontStyleFlags _fontStyleFlags;

	[DefaultSerialization("FontColor")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _iFontColor = Color.Black.ToArgb();

	[DefaultSerialization("BackgroundColor")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private INullableColor _backgroundColor;

	[DefaultSerialization("Bitmap")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stBitmapID;

	[DefaultSerialization("Transparent")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bTransparent;

	[DefaultSerialization("TransparentColor")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private INullableColor _transparentColor;

	public string FontName
	{
		get
		{
			return _stFontName;
		}
		set
		{
			_stFontName = value;
		}
	}

	public float FontSize
	{
		get
		{
			return _fFontSize;
		}
		set
		{
			_fFontSize = value;
		}
	}

	public FontStyleFlags Style
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _fontStyleFlags;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_fontStyleFlags = value;
		}
	}

	public Color FontColor
	{
		get
		{
			return Color.FromArgb(_iFontColor);
		}
		set
		{
			_iFontColor = value.ToArgb();
		}
	}

	public INullableColor BackgroundColor
	{
		get
		{
			return _backgroundColor;
		}
		set
		{
			_backgroundColor = value;
		}
	}

	public string BitmapID
	{
		get
		{
			return _stBitmapID;
		}
		set
		{
			_stBitmapID = value;
		}
	}

	public bool Transparent
	{
		get
		{
			return _bTransparent;
		}
		set
		{
			_bTransparent = value;
		}
	}

	public INullableColor TransparentColor
	{
		get
		{
			return _transparentColor;
		}
		set
		{
			_transparentColor = value;
		}
	}
}
