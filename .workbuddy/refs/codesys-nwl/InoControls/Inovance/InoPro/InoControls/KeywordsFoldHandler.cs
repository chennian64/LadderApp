using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class KeywordsFoldHandler : IFoldHandler
{
	private LList<KeywordsPair> _keywords = new LList<KeywordsPair>();

	public KeywordsFoldHandler(KeywordsPair[] keywords)
	{
		_keywords.AddRange(keywords);
	}

	public int GetFoldLevel(Buffer buffer, int nLine)
	{
		return buffer.OffsetManager.GetFoldLevel(nLine);
	}
}
