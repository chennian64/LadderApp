namespace Inovance.InoPro.InoControls;

public class KeywordsPair
{
	public string Start { get; private set; }

	public string End { get; private set; }

	public KeywordsPair(string start, string end)
	{
		Start = start;
		End = end;
	}
}
