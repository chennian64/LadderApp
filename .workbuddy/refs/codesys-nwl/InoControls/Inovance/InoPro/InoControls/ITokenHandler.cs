using System.Drawing;

namespace Inovance.InoPro.InoControls;

public interface ITokenHandler
{
	void HandleToken(byte nId, int nOffset, int nLength, Graphics g, IInlineTextBox inlineTextBox);
}
