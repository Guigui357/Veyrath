# Veyrath 6.0 Mobile — compilação sem PC

Este pacote contém o jogo original e um workflow de compilação Android no GitHub Actions. Não contém um APK pré-compilado.

1. Extraia o ZIP no Android. Crie um repositório no GitHub.
2. Envie os arquivos preservando a estrutura de pastas, inclusive `.github/workflows/android.yml` (use um cliente Git no celular se o navegador não permitir enviar pastas).
3. Na aba Actions, escolha Veyrath Android APK e Run workflow. Um push também dispara a compilação.
4. Quando terminar com sucesso, abra a execução e baixe o artefato Veyrath-Android. Extraia o ZIP do artefato e instale o APK de depuração.

O workflow usa SDK 35, NDK r28c, SDL 3.2.28 e JDK 17. O APK pretende incluir ARM de 32 e 64 bits, Android 7+ e OpenGL ES 3.0+. A compilação Android e a execução no aparelho não foram verificadas nesta revisão. O GitHub precisa ter Actions habilitado e acesso aos downloads de dependências.
