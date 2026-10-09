namespace Inovance.InoPro.InoControls;

public class ExplicitFoldHandler : IFoldHandler
{
	public int GetFoldLevel(Buffer buffer, int nLine)
	{
		if (nLine == 0)
		{
			return 0;
		}
		int num = buffer.GetFoldLevel(nLine - 1);
		string lineText = buffer.GetLineText(nLine - 1);
		int num2 = 0;
		int num3 = 0;
		for (int i = 0; i < lineText.Length; i++)
		{
			switch (lineText[i])
			{
			case '{':
				num2++;
				num3 = 0;
				if (num2 == 3)
				{
					num += buffer.Properties.TabSize;
					num2 = 0;
				}
				break;
			case '}':
				num2 = 0;
				num3++;
				if (num3 == 3)
				{
					if (num >= buffer.Properties.TabSize)
					{
						num -= buffer.Properties.TabSize;
					}
					num3 = 0;
				}
				break;
			default:
				num2 = 0;
				num3 = 0;
				break;
			}
		}
		return num;
	}
}
