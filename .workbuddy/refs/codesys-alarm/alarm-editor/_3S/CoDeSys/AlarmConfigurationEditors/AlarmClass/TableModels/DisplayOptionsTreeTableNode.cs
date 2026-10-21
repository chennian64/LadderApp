using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

internal sealed class DisplayOptionsTreeTableNode : AlarmObjectTreeTableNode, ITreeTableNode
{
	private AlarmState _state;

	private IDisplayOptions _displayOptions;

	private DisplayOptionsTreeTableModel _owningModel;

	internal AlarmState State => _state;

	internal IDisplayOptions DisplayOptions
	{
		get
		{
			return _displayOptions;
		}
		set
		{
			_displayOptions = value;
		}
	}

	internal DisplayOptionsTreeTableNode(IDisplayOptions displayOptions, AlarmState state, DisplayOptionsTreeTableModel owningModel)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		_displayOptions = displayOptions;
		_state = state;
		_owningModel = owningModel;
	}

	private FontStyle ConvertFontStyleFlags(FontStyleFlags eFontStyleFlags)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		FontStyle fontStyle = FontStyle.Regular;
		if ((2 & eFontStyleFlags) != 0)
		{
			fontStyle |= FontStyle.Bold;
		}
		if ((1 & eFontStyleFlags) != 0)
		{
			fontStyle |= FontStyle.Italic;
		}
		if ((4 & eFontStyleFlags) != 0)
		{
			fontStyle |= FontStyle.Underline;
		}
		if ((8 & eFontStyleFlags) != 0)
		{
			fontStyle |= FontStyle.Strikeout;
		}
		return fontStyle;
	}

	public int GetIndex(ITreeTableNode node)
	{
		return _owningModel.Sentinel.GetIndex(node);
	}

	public object GetValue(int nColumnIndex)
	{
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Unknown result type (might be due to invalid IL or missing references)
		object result = string.Empty;
		switch (nColumnIndex)
		{
		case 0:
			result = Utils.GetAlarmStateName(_state);
			break;
		case 1:
		{
			Font font = null;
			Color color = Color.Black;
			if (_displayOptions != null)
			{
				string fontName = _displayOptions.FontName;
				if (fontName != null)
				{
					float emSize = Utils.FontSizePx2Pt(_displayOptions.FontSize);
					FontStyle style = ConvertFontStyleFlags(_displayOptions.Style);
					font = new Font(fontName, emSize, style);
				}
				color = _displayOptions.FontColor;
			}
			result = new ColorFont(color, font);
			break;
		}
		case 2:
			if (_displayOptions != null)
			{
				INullableColor backgroundColor = _displayOptions.BackgroundColor;
				if (backgroundColor != null)
				{
					result = backgroundColor.Color;
				}
			}
			break;
		case 3:
			if (_displayOptions != null && _displayOptions.BitmapID != null)
			{
				result = _displayOptions.BitmapID;
			}
			break;
		case 4:
			if (_displayOptions != null)
			{
				result = _displayOptions.Transparent;
			}
			break;
		case 5:
			if (_displayOptions != null)
			{
				INullableColor transparentColor = _displayOptions.TransparentColor;
				if (transparentColor != null)
				{
					result = transparentColor.Color;
				}
			}
			break;
		}
		return result;
	}

	public bool IsEditable(int nColumnIndex)
	{
		bool result = false;
		switch (nColumnIndex)
		{
		case 0:
			result = false;
			break;
		case 1:
			result = true;
			break;
		case 2:
			result = true;
			break;
		case 3:
			result = true;
			break;
		case 4:
			if (_displayOptions != null)
			{
				result = !string.IsNullOrEmpty(_displayOptions.BitmapID);
			}
			break;
		case 5:
			if (_displayOptions != null)
			{
				result = !string.IsNullOrEmpty(_displayOptions.BitmapID) && _displayOptions.Transparent;
			}
			break;
		}
		return result;
	}

	public void SetValue(int nColumnIndex, object value)
	{
		int index = GetIndex(this);
		_owningModel.RaiseDisplayOptionsChanged(this, index, nColumnIndex, value);
	}
}
