using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class DummyTokenHandler : ITokenHandler
{
	public void HandleToken(byte nId, int nOffset, int nLength, Graphics g, IInlineTextBox inlineTextBox)
	{
	}
}
