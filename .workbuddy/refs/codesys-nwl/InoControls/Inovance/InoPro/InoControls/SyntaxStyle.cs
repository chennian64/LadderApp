using System;
using System.Drawing;
using _3S.CoDeSys.PInvoke;

namespace Inovance.InoPro.InoControls;

public class SyntaxStyle : IDisposable
{
	private Brush _backgroundBrush;

	private Color _backgroundColor;

	private bool _bDisposed;

	private IntPtr _fontHandle = IntPtr.Zero;

	private FontStyle _fontStyle;

	private Color _foregroundColor;

	private Properties _properties;

	internal Brush BackgroundBrush
	{
		get
		{
			if (_backgroundBrush == null)
			{
				_backgroundBrush = new SolidBrush(_backgroundColor);
			}
			return _backgroundBrush;
		}
	}

	public Color BackgroundColor => _backgroundColor;

	internal IntPtr FontHandle
	{
		get
		{
			if (_fontHandle == IntPtr.Zero)
			{
				_fontHandle = new Font(_properties.Font, _properties.ZoomedFontSize, _fontStyle).ToHfont();
			}
			return _fontHandle;
		}
	}

	public FontStyle FontStyle => _fontStyle;

	public Color ForegroundColor => _foregroundColor;

	public SyntaxStyle(Properties properties, Color foregroundColor, Color backgroundColor, FontStyle fontStyle)
	{
		_properties = properties;
		_foregroundColor = foregroundColor;
		_backgroundColor = backgroundColor;
		_fontStyle = fontStyle;
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	private void Dispose(bool bDisposing)
	{
		if (!_bDisposed)
		{
			InvalidateFontHandle();
			if (_backgroundBrush != null)
			{
				_backgroundBrush.Dispose();
				_backgroundBrush = null;
			}
		}
		_bDisposed = true;
	}

	~SyntaxStyle()
	{
		Dispose(bDisposing: false);
	}

	internal void InvalidateFontHandle()
	{
		if (_fontHandle != IntPtr.Zero)
		{
			Gdi32.DeleteObject(_fontHandle);
			_fontHandle = IntPtr.Zero;
		}
	}
}
