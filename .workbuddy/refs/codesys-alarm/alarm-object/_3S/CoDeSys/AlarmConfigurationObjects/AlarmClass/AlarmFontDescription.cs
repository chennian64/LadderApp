namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass;

public sealed class AlarmFontDescription : IAlarmFontDescription
{
	private string _stFontName;

	private float _fFontSize;

	private int _iFontStyle;

	public string Name => _stFontName;

	public float Size => _fFontSize;

	public int Style => _iFontStyle;

	internal AlarmFontDescription(string stFontName, float fFontSize, int iFontStyle)
	{
		_stFontName = stFontName;
		_fFontSize = fFontSize;
		_iFontStyle = iFontStyle;
	}

	public override int GetHashCode()
	{
		return ToString().GetHashCode();
	}

	public override bool Equals(object obj)
	{
		return ToString().Equals(obj.ToString());
	}

	public override string ToString()
	{
		return $"{_stFontName}, size {_fFontSize}, style {_iFontStyle}";
	}
}
