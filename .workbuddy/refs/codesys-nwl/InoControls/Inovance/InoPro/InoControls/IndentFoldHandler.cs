namespace Inovance.InoPro.InoControls;

public class IndentFoldHandler : IFoldHandler
{
	public int GetFoldLevel(Buffer buffer, int nLine)
	{
		string lineText = buffer.GetLineText(nLine);
		int num = 0;
		int tabSize = buffer.Properties.TabSize;
		for (int i = 0; i < lineText.Length; i++)
		{
			switch (lineText[i])
			{
			case '\t':
				num += tabSize - num % tabSize;
				continue;
			case ' ':
				num++;
				continue;
			}
			break;
		}
		return num;
	}
}
