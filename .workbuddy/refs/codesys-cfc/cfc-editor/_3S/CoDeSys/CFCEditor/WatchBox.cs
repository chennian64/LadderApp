#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Text;
using System.Globalization;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.OnlineUI;

namespace _3S.CoDeSys.CFCEditor;

public class WatchBox : ICFCWatchBox
{
	private ICFCItem _item;

	private IVarRef _varRef;

	private IOnlineVarRef _onlineVarRef;

	private DisplayMode _displayMode;

	private IConverterToIEC _converter;

	private Size _size = Size.Empty;

	private OnlineState _onlineState;

	private Point _location = new Point(-1, -1);

	private bool _bReleased;

	private bool _bShowPreparedValue;

	private bool _bFlowControl;

	private bool _bMonitoringValueShortened;

	private bool _bPreparedValueShortened;

	private static Font s_font;

	private static Brush s_foregroundBrush;

	private static Brush s_backgroundBrush;

	private static Brush s_borderBrush;

	private static Pen s_borderPen;

	private static StringFormat s_stringFormat;

	private static Size s_avgCharSize;

	private static Point[] s_threePoints;

	private static readonly string TEST_STRING;

	private static readonly IConverterToIEC s_binaryConverter;

	private static readonly IConverterToIEC s_decimalConverter;

	private static readonly IConverterToIEC s_hexadecimalConverter;

	private static Brush s_brushFlowControlReachedForeground;

	private static Brush s_brushFlowControlReachedForegroundForced;

	private static Brush s_brushFlowControlReachedBackground;

	private static Brush s_brushFlowControlReachedBorder;

	private static Pen s_penFlowControlReachedBorder;

	private static Brush s_brushFlowControlNotReachedForeground;

	private static Brush s_brushFlowControlNotReachedForegroundForced;

	private static Brush s_brushFlowControlNotReachedBackground;

	private static Brush s_brushFlowControlNotReachedBorder;

	private static Pen s_penFlowControlNotReachedBorder;

	public ICFCItem Item => _item;

	public IOnlineVarRef OnlineVarRef => _onlineVarRef;

	public Rectangle Bounds => new Rectangle(Location, Size);

	public Size Size
	{
		get
		{
			if (_size == Size.Empty)
			{
				return GetSize();
			}
			return _size;
		}
	}

	internal bool IsShortened
	{
		get
		{
			if (!_bPreparedValueShortened)
			{
				return _bMonitoringValueShortened;
			}
			return true;
		}
	}

	public Point Location
	{
		get
		{
			return _location;
		}
		set
		{
			_location = value;
		}
	}

	internal bool ReachedOnly { get; set; }

	public string ValueString
	{
		get
		{
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			//IL_0037: Unknown result type (might be due to invalid IL or missing references)
			//IL_0025: Unknown result type (might be due to invalid IL or missing references)
			//IL_002a: Unknown result type (might be due to invalid IL or missing references)
			try
			{
				TypeClass val = (TypeClass)29;
				if (_varRef.WatchExpression.Type != null)
				{
					val = ((IType)_varRef.WatchExpression.Type).Class;
				}
				return _converter.GetLiteralText(SafeGetValue(), val);
			}
			catch
			{
				return "???";
			}
		}
	}

	internal IVarRef VarRef => _varRef;

	private bool IsReached
	{
		get
		{
			IOnlineVarRef onlineVarRef = _onlineVarRef;
			IOnlineVarRef5 val = (IOnlineVarRef5)(object)((onlineVarRef is IOnlineVarRef5) ? onlineVarRef : null);
			if (val != null && val.FlowControl)
			{
				return val.Reached;
			}
			return false;
		}
	}

	public WatchBox(ICFCItem item, IVarRef varRef, IOnlineVarRef onlineVarRef, DisplayMode displayMode, bool bShowPreparedValue, bool bFlowControlEnabled, OnlineState onlineState)
	{
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_007c: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_009c: Expected I4, but got Unknown
		if (item == null)
		{
			throw new ArgumentNullException("element");
		}
		if (varRef == null)
		{
			throw new ArgumentNullException("varRef");
		}
		if (onlineVarRef == null)
		{
			throw new ArgumentNullException("onlineVarRef");
		}
		_item = item;
		_varRef = varRef;
		_onlineVarRef = onlineVarRef;
		_displayMode = GetEffectiveDisplayMode(displayMode);
		_bShowPreparedValue = bShowPreparedValue;
		_bFlowControl = bFlowControlEnabled;
		_onlineState = onlineState;
		DisplayMode displayMode2 = _displayMode;
		switch ((int)displayMode2)
		{
		default:
			_converter = s_decimalConverter;
			break;
		case 0:
			_converter = s_binaryConverter;
			break;
		case 2:
			_converter = s_hexadecimalConverter;
			break;
		}
	}

	public WatchBox(bool bFlowControlEnabled)
	{
		_size = Size.Empty;
		_bFlowControl = bFlowControlEnabled;
	}

	static WatchBox()
	{
		s_avgCharSize = Size.Empty;
		s_threePoints = new Point[3];
		TEST_STRING = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
		s_binaryConverter = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)0);
		s_decimalConverter = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)1);
		s_hexadecimalConverter = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)2);
		UpdateGdiObjects();
	}

	private static void UpdateGdiObjects()
	{
		s_font = new Font(OptionsHelper.Font, 0.85f * OptionsHelper.FontSize);
		s_foregroundBrush = new SolidBrush(Color.FromArgb(128, OptionsHelper.MonitoringForegroundColor));
		s_backgroundBrush = new SolidBrush(Color.FromArgb(128, OptionsHelper.MonitoringBackgroundColor));
		s_borderBrush = new SolidBrush(ControlPaint.Dark(OptionsHelper.MonitoringBackgroundColor));
		s_borderPen = new Pen(ControlPaint.Dark(OptionsHelper.MonitoringBackgroundColor));
		s_brushFlowControlReachedForeground = new SolidBrush(Color.FromArgb(128, OptionsHelper.FlowControlForegroundColor));
		s_brushFlowControlReachedForegroundForced = new SolidBrush(Color.FromArgb(128, Color.Red));
		s_brushFlowControlReachedBackground = new SolidBrush(Color.FromArgb(128, OptionsHelper.FlowControlBackgroundColor));
		s_brushFlowControlReachedBorder = new SolidBrush(ControlPaint.Dark(OptionsHelper.FlowControlBackgroundColor));
		s_penFlowControlReachedBorder = new Pen(ControlPaint.Dark(OptionsHelper.FlowControlBackgroundColor));
		s_brushFlowControlNotReachedForeground = new SolidBrush(Color.FromArgb(128, Color.Gray));
		s_brushFlowControlNotReachedForegroundForced = new SolidBrush(Color.FromArgb(128, Color.Red));
		s_brushFlowControlNotReachedBackground = new SolidBrush(Color.FromArgb(128, Color.White));
		s_brushFlowControlNotReachedBorder = Brushes.Gray;
		s_penFlowControlNotReachedBorder = Pens.Gray;
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Center;
		s_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		s_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		s_stringFormat.LineAlignment = StringAlignment.Center;
		s_stringFormat.Trimming = StringTrimming.None;
		s_avgCharSize = Size.Empty;
	}

	public void Release()
	{
		_bReleased = true;
	}

	public void Paint(Graphics gfx, int nHeight, Color backgroundColor)
	{
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Invalid comparison between Unknown and I4
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		bool flag = false;
		bool flag2 = false;
		if (gfx == null)
		{
			throw new ArgumentNullException("gfx");
		}
		Size size = GetSize(gfx);
		string text = string.Empty;
		string text2 = string.Empty;
		if (_size.Width > 0 && !_bReleased && (int)_onlineVarRef.State != 1)
		{
			flag = _onlineVarRef.Forced;
			flag2 = _varRef.GetFlag((VarRefFlag)1);
			if ((int)_onlineVarRef.State == 0)
			{
				text = GetTextDisplay(_onlineVarRef.Value, _onlineVarRef.Expression.Type, out _bMonitoringValueShortened);
				UpdateGdiObjects();
				if (_bShowPreparedValue && _onlineVarRef.PreparedValue != null)
				{
					text2 = " <" + GetTextDisplay(_onlineVarRef.PreparedValue, _onlineVarRef.Expression.Type, out _bPreparedValueShortened) + ">";
				}
			}
			else
			{
				text = "???";
			}
		}
		gfx.FillRectangle(GetBackgroundBrush(), _location.X, _location.Y + (nHeight - size.Height) / 2, size.Width, size.Height);
		gfx.DrawRectangle(GetBorderPen(), _location.X, _location.Y + (nHeight - size.Height) / 2, size.Width, size.Height);
		if (flag)
		{
			Rectangle rectangle = new Rectangle(new Point(_location.X, _location.Y + (nHeight - size.Height) / 2), new Size(Bounds.Height, Bounds.Height));
			gfx.FillRectangle(Brushes.DarkRed, rectangle);
			gfx.DrawString("F", s_font, Brushes.White, rectangle, s_stringFormat);
		}
		else if (flag2)
		{
			Rectangle rectangle2 = new Rectangle(new Point(_location.X, _location.Y + (nHeight - size.Height) / 2), new Size(Bounds.Height, Bounds.Height));
			gfx.FillRectangle(Brushes.DarkGreen, rectangle2);
			gfx.DrawString("C", s_font, Brushes.White, rectangle2, s_stringFormat);
		}
		int num = size.Width;
		if (IsShortened)
		{
			num -= size.Height;
			int num2 = _location.Y + nHeight / 2;
			int y = num2 - 4;
			int y2 = num2 + 4;
			int num3 = _location.X + num;
			int x = num3 + 4;
			s_threePoints[0].X = num3;
			s_threePoints[0].Y = y;
			s_threePoints[1].X = x;
			s_threePoints[1].Y = num2;
			s_threePoints[2].X = num3;
			s_threePoints[2].Y = y2;
			gfx.FillPolygon(s_borderBrush, s_threePoints);
		}
		gfx.DrawString(ReachedOnly ? string.Empty : (string.IsNullOrEmpty(text2) ? text : (text + text2)), s_font, GetForegroundBrush(), new RectangleF(_location.X, _location.Y + (nHeight - size.Height) / 2, num, size.Height), s_stringFormat);
	}

	private string GetTextDisplay(object value, ICompiledType type, out bool bShortend)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between Unknown and I4
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I4
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Expected I4, but got Unknown
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Invalid comparison between Unknown and I4
		//IL_0117: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fe: Unknown result type (might be due to invalid IL or missing references)
		bShortend = false;
		string empty = string.Empty;
		try
		{
			TypeClass @class = ((IType)type).Class;
			if ((int)@class == 24 || (int)@class == 23)
			{
				@class = ((IType)type.DeRefType).Class;
			}
			switch (@class - 14)
			{
			case 2:
			case 3:
			{
				empty = (string)value;
				char c = (((int)((IType)type).Class == 16) ? '\'' : '"');
				if (empty.Length > 10)
				{
					empty = empty.Substring(0, 10);
					bShortend = true;
				}
				empty = c + empty;
				if (!bShortend)
				{
					empty += c;
				}
				break;
			}
			case 0:
			case 1:
			{
				empty = ((!(value is float num)) ? ((double)value).ToString("G" + 3, NumberFormatInfo.InvariantInfo) : num.ToString("G" + 3, NumberFormatInfo.InvariantInfo));
				string literalText = _converter.GetLiteralText(value, @class);
				bShortend = empty != literalText;
				break;
			}
			default:
				empty = _converter.GetLiteralText(value, @class);
				break;
			}
		}
		catch
		{
			empty = "???";
		}
		return empty;
	}

	private Size GetSize()
	{
		return GetSize(null);
	}

	private Size GetSize(Graphics gfx)
	{
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Invalid comparison between Unknown and I4
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_0063: Invalid comparison between Unknown and I4
		//IL_0082: Unknown result type (might be due to invalid IL or missing references)
		//IL_0120: Expected I4, but got Unknown
		//IL_0136: Unknown result type (might be due to invalid IL or missing references)
		//IL_013b: Unknown result type (might be due to invalid IL or missing references)
		//IL_013c: Unknown result type (might be due to invalid IL or missing references)
		//IL_014e: Expected I4, but got Unknown
		//IL_03c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_03c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_03ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_03dc: Expected I4, but got Unknown
		//IL_01a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b9: Expected I4, but got Unknown
		//IL_023f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0244: Unknown result type (might be due to invalid IL or missing references)
		//IL_0245: Unknown result type (might be due to invalid IL or missing references)
		//IL_0257: Expected I4, but got Unknown
		//IL_02eb: Unknown result type (might be due to invalid IL or missing references)
		//IL_02f0: Unknown result type (might be due to invalid IL or missing references)
		//IL_02f1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0303: Expected I4, but got Unknown
		//IL_01f4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01f9: Unknown result type (might be due to invalid IL or missing references)
		//IL_01fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_020c: Expected I4, but got Unknown
		//IL_0379: Unknown result type (might be due to invalid IL or missing references)
		//IL_037e: Unknown result type (might be due to invalid IL or missing references)
		//IL_037f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0391: Expected I4, but got Unknown
		//IL_0406: Unknown result type (might be due to invalid IL or missing references)
		//IL_040b: Unknown result type (might be due to invalid IL or missing references)
		//IL_040c: Unknown result type (might be due to invalid IL or missing references)
		//IL_041e: Expected I4, but got Unknown
		if ((_size == Size.Empty && _varRef != null) || (_size != Size.Empty && _varRef != null && _onlineVarRef != null))
		{
			TypeClass @class = ((IType)_varRef.WatchExpression.Type).Class;
			if ((int)@class == 24 || (int)@class == 23)
			{
				@class = ((IType)_varRef.WatchExpression.Type.DeRefType).Class;
			}
			int num = 0;
			switch ((int)@class)
			{
			case 0:
			case 1:
				num = "FALSE".Length;
				break;
			case 2:
			case 10:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#11111111".Length, 
					2 => "16#FF".Length, 
					_ => "255".Length, 
				};
				break;
			}
			case 19:
				num = "D#2004-08-13".Length;
				break;
			case 20:
				num = "DT#2004-08-13-10:34:57.999".Length;
				break;
			case 4:
			case 8:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#11111111111111111111111111111111".Length, 
					2 => "16#FFFFFFFF".Length, 
					_ => "-2147483647".Length, 
				};
				break;
			}
			case 25:
				num = 10;
				break;
			case 7:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#1111111111111111".Length, 
					2 => "16#FFFF".Length, 
					_ => "-32767".Length, 
				};
				break;
			}
			case 5:
			case 9:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#1111111111111111111111111111111111111111111111111111111111111111".Length, 
					2 => "16#FFFFFFFFFFFFFFFF".Length, 
					_ => "-18446744073709551615".Length, 
				};
				break;
			}
			case 14:
			case 15:
				num = 3 + "-.E-308 ".Length;
				break;
			case 22:
			case 23:
				num = ((!(_varRef.ApplicationGuid != Guid.Empty)) ? "16#FFFFFFFFFFFFFFFF".Length : ("16#".Length + ((ILanguageModelManager25)APEnvironment.LanguageModelMgr).CalculatePointerSize(_varRef.ApplicationGuid) * 2));
				break;
			case 6:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#11111111".Length, 
					2 => "16#FF".Length, 
					_ => "-127".Length, 
				};
				break;
			}
			case 16:
			case 17:
				num = 10 + "'' ".Length;
				break;
			case 18:
				num = "T#-47d24h60m60s999.999ms".Length;
				break;
			case 37:
				num = "LTIME#1000d15h23m12s34ms2us44ns".Length;
				break;
			case 21:
				num = "TOD#23:59:59.999".Length;
				break;
			case 12:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#11111111111111111111111111111111".Length, 
					2 => "16#FFFFFFFF".Length, 
					_ => "4294967295".Length, 
				};
				break;
			}
			case 3:
			case 11:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#1111111111111111".Length, 
					2 => "16#FFFF".Length, 
					_ => "65535".Length, 
				};
				break;
			}
			case 13:
			{
				DisplayMode displayMode = _displayMode;
				num = (int)displayMode switch
				{
					0 => "2#1111111111111111111111111111111111111111111111111111111111111111".Length, 
					2 => "16#FFFFFFFFFFFFFFFF".Length, 
					_ => "18446744073709551615".Length, 
				};
				break;
			}
			}
			if (s_avgCharSize == Size.Empty && gfx != null)
			{
				SizeF sizeF = gfx.MeasureString(TEST_STRING, s_font, -1, s_stringFormat);
				s_avgCharSize.Width = (int)Math.Ceiling(sizeF.Width / (float)TEST_STRING.Length);
				s_avgCharSize.Height = (int)Math.Ceiling(sizeF.Height);
			}
			_size = s_avgCharSize;
			try
			{
				if (_bShowPreparedValue && _onlineVarRef != null && _onlineVarRef.PreparedValue != null)
				{
					_size.Width *= num * 2 + 2;
				}
				else
				{
					_size.Width *= num;
				}
				if ((_onlineVarRef != null && _onlineVarRef.Forced) || (_varRef != null && _varRef.GetFlag((VarRefFlag)1)))
				{
					_size.Width += 30;
				}
			}
			catch (Exception)
			{
				_size = Size.Empty;
			}
		}
		return _size;
	}

	private DisplayMode GetEffectiveDisplayMode(DisplayMode globalDisplayMode)
	{
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_0151: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0155: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		//IL_0098: Invalid comparison between Unknown and I4
		//IL_013c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0141: Unknown result type (might be due to invalid IL or missing references)
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_014a: Unknown result type (might be due to invalid IL or missing references)
		//IL_014b: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			if (_varRef == null)
			{
				return globalDisplayMode;
			}
			IExpression watchExpression = _varRef.WatchExpression;
			IExpression3 val = (IExpression3)(object)((watchExpression is IExpression3) ? watchExpression : null);
			if (val == null)
			{
				return globalDisplayMode;
			}
			ICompileContext compileContext = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetCompileContext(_varRef.ApplicationGuid);
			if (compileContext == null)
			{
				return globalDisplayMode;
			}
			IScope val2 = compileContext.CreateGlobalIScope();
			if (val2 == null)
			{
				return globalDisplayMode;
			}
			IVariable variable = val.GetVariable(val2);
			if (variable == null)
			{
				return globalDisplayMode;
			}
			string attributeValue = variable.GetAttributeValue("displaymode");
			if (attributeValue == null && variable.OriginalType != null && (int)((IType)variable.OriginalType).Class == 28)
			{
				ICompiledType originalType = variable.OriginalType;
				IUserdefType val3 = (IUserdefType)(object)((originalType is IUserdefType) ? originalType : null);
				ISignature val4 = val2[val3.SignatureId];
				if (val4 != null && val4.GetFlag((SignatureFlag)4))
				{
					attributeValue = val4.GetAttributeValue("displaymode");
				}
			}
			if (attributeValue == null)
			{
				return globalDisplayMode;
			}
			switch (attributeValue.ToLowerInvariant())
			{
			case "bin":
			case "binary":
				return (DisplayMode)0;
			case "dec":
			case "decimal":
				return (DisplayMode)1;
			case "hex":
			case "hexadecimal":
				return (DisplayMode)2;
			default:
				return globalDisplayMode;
			}
		}
		catch
		{
			return globalDisplayMode;
		}
	}

	private Brush GetForegroundBrush()
	{
		if (_bFlowControl)
		{
			if (IsReached)
			{
				if (_onlineVarRef.Forced)
				{
					return s_brushFlowControlReachedForegroundForced;
				}
				return s_brushFlowControlReachedForeground;
			}
			if (_onlineVarRef.Forced)
			{
				return s_brushFlowControlNotReachedForegroundForced;
			}
			return s_brushFlowControlNotReachedForeground;
		}
		if (SafeGetValue() is bool)
		{
			return Brushes.White;
		}
		return s_foregroundBrush;
	}

	private Brush GetBackgroundBrush()
	{
		if (_bFlowControl)
		{
			if (IsReached)
			{
				return s_brushFlowControlReachedBackground;
			}
			return s_brushFlowControlNotReachedBackground;
		}
		object obj = SafeGetValue();
		if (obj is bool)
		{
			if ((bool)obj)
			{
				return Brushes.Blue;
			}
			return Brushes.Black;
		}
		return s_backgroundBrush;
	}

	private Brush GetBorderBrush()
	{
		if (_bFlowControl)
		{
			if (IsReached)
			{
				return s_brushFlowControlReachedBorder;
			}
			return s_brushFlowControlNotReachedBorder;
		}
		return s_borderBrush;
	}

	private Pen GetBorderPen()
	{
		if (_bFlowControl)
		{
			if (IsReached)
			{
				return s_penFlowControlReachedBorder;
			}
			return s_penFlowControlNotReachedBorder;
		}
		object obj = SafeGetValue();
		if (obj is bool)
		{
			if ((bool)obj)
			{
				return Pens.Blue;
			}
			return Pens.Black;
		}
		return s_borderPen;
	}

	private object SafeGetValue()
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			if ((int)_onlineVarRef.State == 0)
			{
				return _onlineVarRef.Value;
			}
			return null;
		}
		catch
		{
			return null;
		}
	}

	public void PrepareValue()
	{
		//IL_00d4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00db: Invalid comparison between Unknown and I4
		//IL_014d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0198: Unknown result type (might be due to invalid IL or missing references)
		//IL_01af: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b5: Invalid comparison between Unknown and I4
		IChangeForceValueService val = null;
		if (OnlineVarRef == null || OnlineVarRef.Expression == null || OnlineVarRef.Expression.Type == null)
		{
			return;
		}
		if (OnlineVarRef is IOnlineVarRef6 && ((IOnlineVarRef5)/*isinst with value type is only supported in some contexts*/).FlowControl)
		{
			APEnvironment.MessageService.Error(Strings.FlowValuesCannotBeForcedOrWritten, "FlowValuesCannotBeForcedOrWritten", new object[0]);
		}
		else
		{
			if (_varRef == null || _varRef.AddressInfo is IComplexAddressInfo)
			{
				return;
			}
			if (_varRef.GetFlag((VarRefFlag)1))
			{
				APEnvironment.MessageService.Error(((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), "CouldNotPrepareOrForceConstants"), "CouldNotPrepareOrForceConstants", new object[0]);
				return;
			}
			object obj = null;
			if ((int)((IType)OnlineVarRef.Expression.Type).Class == 25 && OnlineVarRef is IOnlineVarRef6)
			{
				IOnlineVarRef onlineVarRef = OnlineVarRef;
				IMonitoringExpression monitoringExpression = (IMonitoringExpression)(object)((IOnlineVarRef6)((onlineVarRef is IOnlineVarRef6) ? onlineVarRef : null)).GetMonitoringExpression();
				if (monitoringExpression != null && monitoringExpression.VarRef != null && monitoringExpression.VarRef.ConstantValue != null)
				{
					APEnvironment.MessageService.Information(((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), "CouldNotForceEnum"), "CouldNotForceEnum", new object[0]);
					return;
				}
			}
			if ((int)OnlineVarRef.State != 0)
			{
				APEnvironment.MessageService.Information(((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), "CouldNotForceInvalid"), "CouldNotForceInvalid", new object[0]);
				return;
			}
			if ((int)((IType)OnlineVarRef.Expression.Type).Class == 0 || (int)((IType)OnlineVarRef.Expression.Type).Class == 1)
			{
				if (OnlineVarRef.Forced)
				{
					val = APEnvironment.CreateChangeForceValueService();
					Debug.Assert(val != null);
					obj = OnlineVarRef.PreparedValue;
					if (ChangeForceValueServiceInvoke(val, ((IExprement)OnlineVarRef.Expression).ToString(), OnlineVarRef.Expression.Type, OnlineVarRef.Value.ToString(), ref obj, OnlineVarRef.Forced, _onlineState.OnlineApplication))
					{
						OnlineVarRef.PreparedValue = obj;
					}
					return;
				}
				bool num = (bool)OnlineVarRef.Value;
				bool? flag = null;
				if (OnlineVarRef.PreparedValue != null)
				{
					if (OnlineVarRef.PreparedValue == PreparedValues.Unforce || OnlineVarRef.PreparedValue == PreparedValues.UnforceAndRestore)
					{
						flag = null;
					}
					else if (OnlineVarRef.PreparedValue is bool)
					{
						flag = (bool)OnlineVarRef.PreparedValue;
					}
				}
				flag = (num ? ((!flag.HasValue) ? new bool?(false) : ((!flag.Value) ? new bool?(true) : null)) : ((!flag.HasValue) ? new bool?(true) : ((!flag.Value) ? null : new bool?(false))));
				OnlineVarRef.PreparedValue = flag;
				return;
			}
			val = APEnvironment.CreateChangeForceValueService();
			Debug.Assert(val != null);
			obj = OnlineVarRef.PreparedValue;
			while (ChangeForceValueServiceInvoke(val, ((IExprement)OnlineVarRef.Expression).ToString(), OnlineVarRef.Expression.Type, OnlineVarRef.Value.ToString(), ref obj, OnlineVarRef.Forced, _onlineState.OnlineApplication))
			{
				try
				{
					OnlineVarRef.PreparedValue = obj;
					break;
				}
				catch
				{
					string text = string.Format(((IEngine)APEnvironment.Engine).ResourceManager.GetString(typeof(Strings), "WrongValueType"), OnlineVarRef.Expression.Type);
					APEnvironment.MessageService.Error(text, "WrongValueType", new object[0]);
				}
			}
		}
	}

	private static bool ChangeForceValueServiceInvoke(IChangeForceValueService cfs, string stExpression, ICompiledType cType, string stCurrentValue, ref object oPreparedValue, bool bForced, Guid application)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (cfs is IChangeForceValueService2)
		{
			return ((IChangeForceValueService2)cfs).Invoke(stExpression, cType, stCurrentValue, ref oPreparedValue, bForced, application);
		}
		return cfs.Invoke(stExpression, ((object)cType).ToString(), stCurrentValue, ref oPreparedValue, bForced);
	}
}
