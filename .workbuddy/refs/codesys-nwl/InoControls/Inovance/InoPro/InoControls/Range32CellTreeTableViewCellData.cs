using System.Globalization;

namespace Inovance.InoPro.InoControls;

public class Range32CellTreeTableViewCellData : GenericCellTreeTableViewCellData
{
	public delegate long Range32ValueConverter(string stValue, bool bSigned);

	private bool _bSigned;

	private Range32ValueConverter _converter;

	private long _lMax;

	private long _lMin;

	private string _stValue;

	public Range32ValueConverter Converter => _converter;

	public long Max => _lMax;

	public long Min => _lMin;

	public bool Signed => _bSigned;

	public override GenericCellDataType Type => GenericCellDataType.Range32;

	public string Value => _stValue;

	public Range32CellTreeTableViewCellData(string stValue, bool bSigned)
	{
		if (bSigned)
		{
			Initialize(stValue, -2147483648L, 2147483647L, bSigned, null);
		}
		else
		{
			Initialize(stValue, 0L, 4294967295L, bSigned, null);
		}
	}

	public Range32CellTreeTableViewCellData(string stValue, long lMin, long lMax, bool bSigned, Range32ValueConverter converter)
	{
		Initialize(stValue, lMin, lMax, bSigned, converter);
	}

	public override int CompareTo(object obj)
	{
		return ToString().CompareTo(obj.ToString());
	}

	private long DefaultConverter(string stValue, bool bSigned)
	{
		NumberStyles numberStyles = NumberStyles.AllowLeadingWhite | NumberStyles.AllowTrailingWhite;
		if (bSigned)
		{
			numberStyles |= NumberStyles.AllowLeadingSign;
		}
		return long.Parse(stValue, numberStyles);
	}

	private void Initialize(string stValue, long lMin, long lMax, bool bSigned, Range32ValueConverter converter)
	{
		_converter = converter;
		if (_converter == null)
		{
			_converter = DefaultConverter;
		}
		_stValue = stValue;
		_bSigned = bSigned;
		_lMin = lMin;
		_lMax = lMax;
	}

	public override string ToString()
	{
		try
		{
			return _stValue.ToString();
		}
		catch
		{
		}
		return string.Empty;
	}

	public string Trim(string stValue)
	{
		long num = _converter(stValue, _bSigned);
		if (num < _lMin)
		{
			num = _lMin;
		}
		else if (num > _lMax)
		{
			num = _lMax;
		}
		return num.ToString();
	}

	public bool Validate(string stValue)
	{
		long num = _converter(stValue, _bSigned);
		if (num >= _lMin)
		{
			return num <= _lMax;
		}
		return false;
	}
}
